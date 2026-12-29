// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

// The parser's half of the resident link (:accel.resident). A link parses the program as one translation unit, so a
// process forked at a unit's end holds everything parsed before it. resume_parse gives that parser another lex of the
// program. What it has parsed must be in the new one as it was, with all the program as a whole told it; the rest is
// laid over what was left to parse, so that no position the parser holds changes.

module ftlc.front;

import std.compat;

extern "C++" {

namespace Ftl {

namespace {

u64 mix(u64 h, u64 v) { return std::rotl((h ^ v) * 0x9e3779b97f4a7c15ull, 29); }

bool holds_text(const Token& t) {
    return (t.kind == Tok::StrLit && !(t.suffix & SufUnterminated)) || t.kind == Tok::PPNumber || t.kind == Tok::EmbedLit;
}

// A token as lexed. The value of a punctuator is the parser's: its bracket's way to the other one.
u64 hash_token(u64 h, const LexResult& l, const Token& t) {
    h = mix(h, u64(t.kind) | u64(t.suffix) << 8 | u64(t.line_start) << 16 | u64(t.space) << 17);
    h = mix(h, u64(t.line) << 32 | t.col);
    if (t.spelling) h = mix(h, fnv1a(l.strings[t.spelling - 1]));
    if (holds_text(t)) return mix(h, fnv1a(l.strings[t.str]));
    if (t.kind == Tok::Ident) return mix(h, t.sym);
    if (t.kind == Tok::IntLit || t.kind == Tok::FloatLit || t.kind == Tok::CharLit) return mix(h, u64(t.ival));
    return h;
}

// The attributes written before `end` were taken out of the tokens: they are part of what was lexed there. They are
// hashed apart, so that the hash at `end` is the same however many steps lead there. Both lists are in order.
struct Lexed {
    const LexResult& l;
    u64 tokens = 0, attrs = 0, hosts = 0;
    usize token = 0, attr = 0, host = 0;
    u64 upto(usize end) {
        for (; token < end; ++token) tokens = hash_token(tokens, l, l.tokens[token]);
        for (; attr < l.attrs.size() && l.attrs[attr].at < end; ++attr) {
            const LexResult::AttrRec& r = l.attrs[attr];
            for (u64 v : {u64(r.at), u64(r.fn) | u64(r.cls) << 16, u64(r.align) << 32 | r.init_prio,
                          u64(r.alias) << 32 | r.section, u64(r.format) << 32 | r.msg,
                          u64(r.init_fn[0]) << 32 | r.init_fn[1], r.nonnull, r.isa})
                attrs = mix(attrs, v);
        }
        for (; host < l.host_attrs.size() && l.host_attrs[host].at < end; ++host) {
            const LexResult::HostAttr& a = l.host_attrs[host];
            hosts = mix(mix(hosts, u64(a.at) << 32 | a.names[0]), u64(a.names[1]) << 32 | a.names[2]);
        }
        return mix(mix(tokens, attrs), hosts);
    }
};

bool in_order(const LexResult& l) {
    return std::ranges::is_sorted(l.attrs, {}, &LexResult::AttrRec::at)
        && std::ranges::is_sorted(l.host_attrs, {}, &LexResult::HostAttr::at);
}

// What the parser takes from the program as a whole before it parses any of it.
struct Facts {
    usize user_start = 0, runtime_end = 0, plugins = 0, tokens_lib = 0;
    u64 words = 0, texts = 0;
    u8 exc_coro_words = 0;
    bool may_alias = false, sections = false, restrict_forms = false, plugin_attr_lists = false;
    bool operator==(const Facts&) const = default;
};

Facts facts_of(const LexResult& lx, usize user_start) {
    Facts f;
    f.user_start = user_start, f.runtime_end = lx.runtime_end, f.plugins = lx.plugins_used.size();
    f.exc_coro_words = lx.exc_coro_words;
    f.may_alias = lx.may_alias, f.sections = lx.sections, f.restrict_forms = lx.restrict_forms;
    f.plugin_attr_lists = lx.plugin_attr_lists;
    for (const String& s : lx.attr_texts) f.texts = mix(f.texts, fnv1a(s));
    // Which of the words that turn exceptions, coroutines and contracts on the units write.
    Vec<u8> word;
    u8 n = 0;
    each_exc_unit_word(exc_unit_word_count, [&](StringView w) {
        u32 s = interner().intern(w);
        if (s >= word.size()) word.resize(usize{s} + 1, 0);
        word[s] = ++n;
    });
    for (usize i = user_start; i < lx.tokens.size(); ++i)
        if (const Token& t = lx.tokens[i]; t.kind == Tok::Ident && t.sym < word.size() && word[t.sym])
            f.words |= u64{1} << word[t.sym];
    return f;
}

struct Stopped {
    Parser* parser = nullptr;
    Facts facts;
    // At each unit's first token: the hash of what was lexed before it, and the last line there.
    UnorderedMap<usize, Pair<u64, u32>> marks;
    u64 setup = 0;  // of what the plan says about the units parsed
    u32 line = 0;
    usize lexed = 0;  // the strings the lexer made
    Vec<u32> texts;   // the ones its tokens name, in the tokens' order
    Vec<u32> order;   // string_order's
};
Stopped stopped;

void each_text(const Token& t, auto&& f) {
    if (holds_text(t)) f(t.str);
    if (t.spelling) f(t.spelling - 1);
}

u64 hash_setup(usize units, u32 line) {
    const ParseSetup& s = parse_setup;
    u64 h = mix(u64(s.c_lib_begin) << 32 | s.c_lib_end, u64(s.main_optional) | u64(!!s.missing_interfaces) << 1);
    if (s.main_lines)
        for (usize i = 0; i < min<usize>(s.main_lines->size(), usize{line} + 1); ++i) h = mix(h, (*s.main_lines)[i]);
    if (s.foreign_lines)
        for (u8 v : *s.foreign_lines) h = mix(h, v);
    for (const Vec<Pair<u32, u32>>* reads : {s.line_reads, s.foreign_reads})
        if (reads)
            for (auto [at, read] : *reads)
                if (reads == s.foreign_reads || at <= line) h = mix(h, u64(at) << 32 | read);
    for (const Vec<Vec<u32>>* reads : {s.unit_reads, s.exact_reads})
        if (reads)
            for (usize u = 0; u < min<usize>(reads->size(), units); ++u) {
                h = mix(h, (*reads)[u].size());
                for (u32 r : (*reads)[u]) h = mix(h, r);
            }
    for (const Vec<u8>* by_unit : {s.unit_langs, s.unit_hides_macros})
        if (by_unit)
            for (usize u = 0; u < min<usize>(by_unit->size(), units); ++u) h = mix(h, (*by_unit)[u]);
    return h;
}

void leave_parser() {
    diag_ctx = {};
    Types::struct_display = nullptr;
    Types::enum_display = nullptr;
}

}  // namespace

// parse() where parse_setup.unit_done is set: the same, keeping what a resume needs.
Program resident_parse(LexResult& lx, usize user_start, bool cxx) {
    stopped.facts = facts_of(lx, user_start);
    const bool ordered = in_order(lx);
    const u32 tu_end = interner().intern("__ftl_tu_end");
    Lexed lexed{lx};
    for (usize i = 0; ordered && i < lx.tokens.size(); ++i)
        if (lx.tokens[i].kind == Tok::Ident && lx.tokens[i].sym == tu_end)
            stopped.marks[i + 1] = {lexed.upto(i + 1), lx.tokens[i].line};
    // Room for a longer program: empty declarations before the end, which a longer rest is laid over.
    if (!lx.tokens.empty()) {
        Token spare = lx.tokens.back();
        spare.kind = Tok::Semi;
        lx.tokens.insert(lx.tokens.end() - 1, usize{1} << 16, spare);
    }
    stopped.lexed = lx.strings.size();
    for (const Token& t : lx.tokens) each_text(t, [](u32 s) { stopped.texts.push_back(s); });
    stopped.parser = new Parser(lx, user_start, cxx);
    Program prog = stopped.parser->run();
    leave_parser();
    return prog;
}

void resident_unit_end(usize units) {
    if (!stopped.parser) return;
    auto at = stopped.marks.find(stopped.parser->position());
    if (at == stopped.marks.end()) return;
    stopped.line = at->second.second;
    stopped.setup = hash_setup(units, stopped.line);
    parse_setup.unit_done(units);
}

const char* resume_parse(LexResult& lx, usize user_start, bool cxx, Program& prog) {
    if (!stopped.parser) return "no parser is stopped";
    if (!lx.marks.covers(user_start, lx.tokens.size())) lx.marks.words = LexResult::WordsAll;
    strip_attributes(lx, user_start, cxx);
    if (const char* why = stopped.parser->take_over(lx, user_start)) return why;
    prog = stopped.parser->run_units();
    leave_parser();
    return nullptr;
}

const char* Parser::take_over(LexResult& nx, usize user_start) {
    auto at = stopped.marks.find(pos_);
    if (at == stopped.marks.end() || nx.tokens.empty()) return "the parser is not at a unit's end";
    if (!(facts_of(nx, user_start) == stopped.facts)) return "a property of the whole program changed";
    if (has_coro_ || nx.plugin_attr_lists || !nx.plugins_used.empty()) return "coroutines or plugins";
    const usize n = nx.tokens.size() - 1;  // without its end
    if (pos_ > n || n + 1 > prog_end_) return "the program grew past the room left";
    if (!in_order(nx) || Lexed{nx}.upto(pos_) != at->second.first) return "the program before the unit changed";
    if (hash_setup(tu_count_, stopped.line) != stopped.setup) return "what the units before it read changed";

    // The literals parsed keep their numbers, and the others follow. The output orders its strings by number: each is
    // given the one that a lex of this program alone gives it, those made while parsing after those lexed.
    const u32 lexed = u32(nx.strings.size()), before = u32(lx_.strings.size());
    Vec<u32>& order = stopped.order;
    order.resize(before);
    std::iota(order.begin(), order.end(), 0u);  // what no token names is the library's, numbered alike in both lexes
    for (usize i = stopped.lexed; i < before; ++i) order[i] = lexed + u32(i - stopped.lexed);
    usize k = 0;
    for (usize i = 0; i < pos_; ++i) each_text(nx.tokens[i], [&](u32 s) { order[stopped.texts[k++]] = s; });
    auto follow = [&](u32 s) {
        order.push_back(s);
        lx_.strings.push_back(nx.strings[s]);
        return u32(lx_.strings.size() - 1);
    };
    for (usize i = pos_; i < n; ++i) {
        Token t = nx.tokens[i];
        if (holds_text(t)) t.str = follow(t.str);
        if (t.spelling) t.spelling = follow(t.spelling - 1) + 1;
        toks_[i] = t;
    }
    string_order = &order;
    Token spare = nx.tokens[n];
    spare.kind = Tok::Semi;
    for (usize i = n; i + 1 < prog_end_; ++i) toks_[i] = spare;
    // What was lexed on demand while parsing lies past the program and stays.
    Vec<LexResult::AttrRec> later;
    Vec<LexResult::HostAttr> later_hosts;
    for (const LexResult::AttrRec& r : lx_.attrs)
        if (r.at >= prog_end_) later.push_back(r);
    for (const LexResult::HostAttr& h : lx_.host_attrs)
        if (h.at >= prog_end_) later_hosts.push_back(h);
    // Copies: the driver goes on with `nx`.
    lx_.attrs = nx.attrs;
    lx_.host_attrs = nx.host_attrs;
    lx_.attrs.insert(lx_.attrs.end(), later.begin(), later.end());
    lx_.host_attrs.insert(lx_.host_attrs.end(), later_hosts.begin(), later_hosts.end());
    lx_.line_marks = nx.line_marks;
    lx_.macro_at = nx.macro_at;
    lx_.weak_vars = nx.weak_vars;
    lx_.user_raw_owner = nx.user_raw_owner, lx_.user_raw = nx.user_raw, lx_.user_raw_n = nx.user_raw_n;
    for (auto& [key, v] : nx.asm_regs) lx_.asm_regs.insert_or_assign(key, v);
    for (auto& [key, v] : nx.asm_labels) lx_.asm_labels.insert_or_assign(key, v);
    for (const String& h : nx.includes)
        if (!contains(lx_.includes, h)) lx_.includes.push_back(h);

    // What the constructor made of the program's tokens, for those laid over.
    tu_main_lines_ = parse_setup.main_lines;
    tu_foreign_lines_ = parse_setup.foreign_lines;
    unit_langs_ = parse_setup.unit_langs;
    unit_hides_ = parse_setup.unit_hides_macros;
    c_lib_begin_ = parse_setup.c_lib_begin;
    c_lib_end_ = parse_setup.c_lib_end;
    if (!unit_starts_.empty()) unit_starts_.clear(), record_unit_starts();
    if (table_.size() < interner().size() + 64) table_.resize(interner().size() + 64);
    if (!cxx() || unit_langs_) c_names();
    if (unit_langs_) set_lang(lang_at(pos_));
    peek_lim_ = 0;
    install_diag_context();
    return nullptr;
}

}  // namespace Ftl

}  // extern "C++"
