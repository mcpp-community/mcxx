// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.

module;

#include "lex/keywords.def"

export module ftlc.lex:lexer;

import std.compat;
import ftlc.base;
import :plugin;

export extern "C++" {

namespace Ftl {


enum class Tok : u8 {
    Eof, Ident, IntLit, FloatLit, CharLit, StrLit, LParen, RParen, LBrace, RBrace, LBrack, RBrack, Semi, Comma, Dot,
    Arrow, Question, Colon, ColonColon, Plus, Minus, Star, Slash, Percent, Amp, Pipe, Caret, Tilde, Bang, Assign, Lt,
    Gt, Le, Ge, EqEq, Ne, AmpAmp, PipePipe, Shl, Shr, PlusPlus, MinusMinus, PlusEq, MinusEq, StarEq, SlashEq,
    PercentEq, AmpEq, PipeEq, CaretEq, ShlEq, ShrEq, Ellipsis, Hash,
    LazyBody,
    PPNumber,
#define X(name, text) Kw##name,
    FTL_KEYWORDS(X)
#undef X
    EmbedLit,
    PluginLit,
    Count
};

enum : u8 { NameSpec = 2, NameExpr = 4, NameStmt = 8, NameFixedInt = 16, NameBuiltin = 32, NameBuiltinKnown = 64 };
enum : u8 { NameCls_0 = 0, NameCls_S = NameSpec, NameCls_E = NameExpr, NameCls_SE = NameSpec | NameExpr,
            NameCls_T = NameStmt, NameCls_F = NameFixedInt };
enum KnownSym : u32 {
#define X(name, text) S_kw_##name,
    FTL_KEYWORDS(X)
#undef X
#define X(name, cls) S_##name,
#define K(id, text) S_##id,
    FTL_KNOWN_SYMS(X, K)
#undef K
#undef X
#define A(name) S_##name,
    A(known_end)
#undef A
#define A(name, kw) S_##name = S_kw_##kw,
    A(inline, Inline) A(constexpr, Constexpr) A(typename, Typename) A(noexcept, Noexcept)
#undef A
};
inline constexpr u8 known_name_class[S_known_end] = {
#define X(name, text) 0,
    FTL_KEYWORDS(X)
#undef X
#define X(name, cls) NameCls_##cls,
#define K(id, text) 0,
    FTL_KNOWN_SYMS(X, K)
#undef K
#undef X
};
inline u8 name_class(u32 sym) { return sym < S_known_end ? known_name_class[sym] : 0; }
inline const char* keyword_text(Tok k) {
    switch (k) {
#define X(name, text) \
    case Tok::Kw##name: return text;
        FTL_KEYWORDS(X)
#undef X
        default: return nullptr;
    }
}
inline bool opens(Tok t) { return t == Tok::LParen || t == Tok::LBrace || t == Tok::LBrack; }
inline bool closes(Tok t) { return t == Tok::RParen || t == Tok::RBrace || t == Tok::RBrack; }
inline int nesting(Tok t) { return int{opens(t)} - int{closes(t)}; }
inline int angle_nesting(Tok t) { return t == Tok::Lt ? 1 : t == Tok::Gt ? -1 : t == Tok::Shr ? -2 : 0; }
inline StringView attr_plain_name(StringView m) {
    return m.size() > 4 && m.starts_with("__") && m.ends_with("__") ? m.substr(2, m.size() - 4) : m;
}
inline bool is_target_pragma(StringView w) {
    return w == "target" || w == "push_options" || w == "pop_options" || w == "reset_options";
}
inline bool is_assign_or_incdec(Tok t) { return t == Tok::Assign || (t >= Tok::PlusPlus && t <= Tok::ShrEq); }
inline bool in_ranges(const Vec<Pair<usize, usize>>& rs, usize p) {
    auto it = std::upper_bound(rs.begin(), rs.end(), p, [](usize q, const Pair<usize, usize>& r) { return q < r.first; });
    return it != rs.begin() && p < (it - 1)->second;
}

enum : u8 { SufTemplateNext = 1 };
enum : u8 {
    SufUnsigned = 1,
    SufLong = 2,
    SufLongLong = 4,
    SufNegChar = 4,
    SufFloat = 0x04,
    SufFloatN = 0x08,
    SufBitInt = 0x08,
    SufSoft = 0x10,
    SufUnterminated = 0x40,
    SufImag = 0x40,
    SufRadix = 0x80
};
enum : u8 { SufChar8 = 0x08, SufChar16 = 0x10, SufChar32 = 0x20, SufWide = 0x08 };
enum : u8 { SufStr8 = 0x04 };
enum : u8 { SufRestrictName = 0x80 };
enum : u8 { SufGlobalStd = 0x20, SufGlobalGap = 0x10 };
enum : u8 { SufFallthrough = 1 };

struct Token {
    Tok kind;
    u8 suffix;
    bool line_start;
    bool space;
    u32 line;
    u32 col;
    u32 spelling;
    union {
        i64 ival;
        f64 fval;
        u32 sym;
        u32 str;
    };
    SrcLoc loc() const { return {line, col}; }
};
static_assert(std::is_trivially_default_constructible_v<Token>);
inline bool global_std_name(const Token& t) { return t.kind == Tok::Ident && (t.suffix & SufGlobalStd); }
inline StringView global_std_text(const Token& t) {
    return !global_std_name(t) ? "" : t.suffix & SufGlobalGap ? ":: " : "::";
}
inline constexpr Tok finish_checked[] = {Tok::PPNumber, Tok::StrLit, Tok::CharLit, Tok::KwTemplate, Tok::PluginLit};

inline constexpr StringView exc_unit_text = "throw try co_await co_yield co_return contract_assert pre post "
                                            "exception_ptr current_exception rethrow_exception make_exception_ptr "
                                            "nested_exception throw_with_nested rethrow_if_nested async packaged_task "
                                            "promise future shared_future basic_streambuf streambuf wstreambuf";
inline constexpr usize exc_c_words = 5, exc_cxx_words = 8, exc_unit_word_count = 23;
static_assert(std::ranges::count(exc_unit_text, ' ') + 1 == exc_unit_word_count);
template <class F> void each_exc_unit_word(usize n, F f) {
    StringView s = exc_unit_text;
    for (usize k = 0; k < n && !s.empty(); ++k) {
        usize sp = s.find(' ');
        f(s.substr(0, sp));
        s = sp == StringView::npos ? StringView{} : s.substr(sp + 1);
    }
}
bool exc_library_word(u32 sym);
inline u32 using_namespace(const Vec<Token>& t, usize from, usize to) {
    bool u = from + 2 < to && t[from].kind == Tok::KwUsing && t[from + 1].kind == Tok::Ident;
    return u && t[from + 2].kind == Tok::Colon ? t[from + 1].sym : 0;
}
void link_brackets(Token* t, usize n);
[[gnu::noinline]] usize link_close(Token* t, usize n, usize k);
extern constinit thread_local bool bracket_links_frozen;
inline usize bracket_close(const Token* t, usize n, usize k) {
    i64 d = t[k].ival;
    if (d > 0 && usize(d) < n - k) [[likely]] {
        const Token& c = t[k + usize(d)];
        if (c.ival == -d && u32(c.kind) == u32(t[k].kind) + 1 && opens(t[k].kind)) {
#ifdef FTL_CHECKED
            if (link_close(const_cast<Token*>(t), n, k) != k + usize(d)) fatal("internal: stale bracket link");
#endif
            return k + usize(d);
        }
    }
    return link_close(const_cast<Token*>(t), n, k);
}
[[gnu::noinline]] usize open_scan(const Token* t, usize k, usize lo);
inline usize bracket_open(const Token* t, usize k, usize lo = 0) {
    usize d = 0 - usize(t[k].ival);
    if (t[k].ival < 0 && d <= k && t[k - d].ival == i64(d)
        && u32(t[k - d].kind) + 1 == u32(t[k].kind) && opens(t[k - d].kind)) [[likely]]
        return k - d >= lo ? k - d : SIZE_MAX;
    return open_scan(t, k, lo);
}

struct LexResult {
    Vec<Token> tokens;
    Vec<String> strings;
    UnorderedMap<u64, String> asm_regs;
    UnorderedMap<u64, u32> asm_labels;
    Vec<String> includes;
    using LineMark = Ftl::LineMark;
    Vec<LineMark> line_marks;
    Vec<SrcLoc> macro_at;
    struct AttrRec {
        u32 at = 0;
        u16 fn = 0;
        bool cls = false;
        u32 align = 0;
        u32 init_prio = 0;
        u32 alias = 0;
        u32 section = 0;
        u32 format = 0;
        u32 msg = 0;
        u32 init_fn[2] = {};
        u64 nonnull = 0;
        u64 isa = 0;
    };
    Vec<AttrRec> attrs;
    Vec<String> attr_texts;
    Vec<Pair<u32, String>> pragma_targets;
    struct HostAttr {
        u32 at = 0;
        u32 names[3] = {};
    };
    Vec<HostAttr> host_attrs;
    UnorderedSet<u64> weak_vars;
    struct LazySpan {
        const char* begin;
        u32 len, line, col;
        u32 table = 0;
        u32 ntok = 0, nstr = 0;
        const char* strs = nullptr;
        bool trusted = false;
    };
    Vec<LazySpan> lazy;
    struct LazyImage {
        u32 first = 0, n = 0, table = 0;
        bool trusted = false;
        const u8* recs = nullptr;
        StringView strs, pool;
        const char* src = nullptr;
        u64 src_size = 0;
    };
    Vec<LazyImage> lazy_images;
    usize lazy_bytes = 0;
    const char* lazy_src = nullptr;
    Shared<void> lazy_macros;
    StringView deferred_macros;
    u32 deferred_line = 1;
    Shared<void> predefined_macros;
    const Token* user_raw = nullptr;
    usize user_raw_n = 0;
    Shared<void> user_raw_owner;
    Vec<Shared<void>> lazy_tables;
    Vec<Pair<u16, u32>> lib_hooks;
    void* lib_load = nullptr;
    usize lib_demand_room = 0;
    Vec<u32> unit_syms;
    Vec<u32> pasted_syms;
    bool pasted_name = false;
    bool may_alias = false;
    bool sections = false;
    u8 exc_coro_words = 0;
    enum : u8 { WordThrow = 1, WordExcLib = 2, WordContract = 4, WordCoro = 8, WordAllocOp = 16, WordsAll = 31 };
    struct UnitMarks {
        usize begin = 0, end = 0;
        u8 words = WordsAll;
        Vec<u32> at;
        bool covers(usize from, usize to) const { return begin == from && end - begin == to - from; }
    };
    u32 lazy_count = 0;
    UnitMarks marks;
    usize runtime_end = 0;
    Vec<Pair<usize, usize>> runtime_demanded;
    Vec<Pair<usize, usize>> c_shared_lib;
    String spliced;
    struct PluginUse {
        const Plugin::Plugin* plugin;
        usize index;
        SrcLoc at;
        bool collect = false;
    };
    Vec<PluginUse> plugin_uses;
    Vec<const Plugin::Plugin*> plugins_used;
    Vec<Pair<u32, SrcLoc>> collect_uses;
    Vec<Pair<SrcLoc, String>> collect_errors;
    Vec<Pair<u32, u32>> renames;  // {macro, name}: object-like macros whose replacement is one other name
    struct PluginAttr {
        const Plugin::Plugin* plugin;
        u32 name;
        u32 target;
        u8 kind;
        SrcLoc at, target_at;
        Vec<Token> args;
        Vec<u32> outer;
    };
    Vec<PluginAttr> plugin_attrs;
    bool plugin_attr_lists = false;
    bool alloc_op = false;
    bool restrict_forms = false;
    void (*providers)(void*, LexResult&, usize) = nullptr;
    void* providers_arg = nullptr;
    bool (*preprocessed)(void*, LexResult&, usize) = nullptr;
    void* preprocessed_arg = nullptr;
    Shared<void> final_macros;
    const Vec<const Plugin::Plugin*>* scoped_plugins = nullptr;
    Vec<Pair<u32, const Plugin::Plugin*>> support_given;
    struct LitMessage {
        u8 severity;
        u32 len;
        SrcLoc at;
        String text;
    };
    struct Lit {
        const Plugin::Plugin* plugin;
        String spelling;
        u32 ntok;
        bool reported = false;
        Vec<LitMessage> messages;
    };
    Vec<Lit> lits;
};

const char* token_name(Tok kind);
String spell_token(const LexResult& lx, const Token& t);
String macro_definitions(LexResult& lx);
struct HeaderInt {
    const char* n;
    i64 v;
    char t = 'i';
};
const HeaderInt* find_header_int(StringView name);
bool builtin_header(StringView name, bool cxx, bool angled = false);
bool gnu_type_trait_name(StringView name);
bool pp_header_name(StringView name);
bool pp_library_defined_name(StringView name);
bool pp_header_gated_name(StringView name);
int tgmath_generic(StringView name);
extern u32 first_ident_id;
u32 first_non_keyword_sym();
void set_first_non_keyword_sym(u32 n);
void init_keywords();
void put_utf8(String& out, u32 cp);
u32 decode_utf8(const char*& p, const char* end);
struct LexOptions {
    bool cxx = false;
    bool strict_std = false;
    bool optimize = false;
    bool optimize_size = false;
    bool cxx26 = false;
    bool hardened = false;
    bool spellings = false;
    bool plugin_trace = false;
    const Vec<u8>* unit_langs = nullptr;
    const Vec<u8>* unit_hides_macros = nullptr;
    Vec<Pair<const char*, const char*>> c_ranges;
    const Vec<LineMapEntry>* line_map = nullptr;
    struct ProgramFiles* files = nullptr;
    StringView defer_macros;
    u32 defer_line = 0;
    u8 contracts = 0;
    bool modules = false;
    bool deps_only = false;  // the text is read for module declarations alone, so #embed leaves its file unread
    // -idirafter directories: searched after the built-in headers, as GCC searches them after its own.
    Vec<String> after_dirs;
};
extern LexOptions lex_options;
enum : u8 { ContractIgnore = 1, ContractObserve, ContractEnforce, ContractQuickEnforce };
struct ProgramFiles {
    enum : i32 { Builtin = -1, EmptyName = -2, Unseen = INT32_MIN };
    Vec<u32> first_line;
    Vec<Pair<u32, i32>> includes;
    Vec<String> missing;
    Vec<u32> tok_begin;
    Vec<u32> pushed;
    Vec<Pair<u32, u32>> taken;
    Vec<Pair<u32, u32>> order;
    Vec<u32> out_at;
    Vec<u32> id;
    Vec<u32> id_file;
    void* resolver = nullptr;
    bool (*has_include)(void*, u32, StringView, bool, bool) = nullptr;
    String (*find)(void*, u32, StringView, bool) = nullptr;
    i32 (*late)(void*, u32, StringView, bool, bool) = nullptr;
    Vec<Pair<StringView, u32>> late_files;
    Vec<u32> late_end;
    Vec<LineMapEntry> map;
    u32 next_line = 1;
    bool share = false;
    struct UnitFiles {
        u32 target, root, main_line;
        bool intrinsics;
        String base;
        String home;
    };
    Vec<UnitFiles> units;
    Vec<u32> unit_lines;
    Vec<Pair<u32, u32>> line_alias;
    Vec<u8>* main_lines = nullptr;
    String (*read_guard)(void*, u32, bool*, bool*) = nullptr;
    Vec<Pair<u32, u32>> line_reads;
    Vec<Vec<u32>> unit_read_sets;
    Vec<Vec<u32>> unit_exact_reads;
    i32 target(u32 line) const {
        auto it = std::lower_bound(includes.begin(), includes.end(), line,
                                   [](const Pair<u32, i32>& a, u32 l) { return a.first < l; });
        return it != includes.end() && it->first == line ? it->second : Unseen;
    }
};
extern bool x87_long_double;
extern bool c_before_c23;
extern i64 c_stdc_version;
extern bool gnu89_inline;
extern bool fcommon;
extern const Vec<u8>* unit_contracts;
extern const Vec<u8>* unit_common;
extern Vec<Pair<String, String>> macro_prefix_map;
extern Vec<Pair<u32, String>> unit_base_files;
void lex(StringView src, LexResult& out, bool lazy_bodies = false,
         void (*before_output)(void*, const Token*, usize, LexResult&) = nullptr, void* hook_arg = nullptr);
void lex_plugin_support(StringView text, Vec<Token>& toks, Vec<String>& strs);
void lex_code(const StringView& code, SrcLoc at, LexResult& out, Vec<Token>& toks);
void lex_source(const char* b, const char* e, SrcLoc at, LexResult& out, Vec<Token>& toks);
void provider_support_tokens(const Plugin::Plugin* pl, SrcLoc at, LexResult& out, Vec<Token>& toks);
void plugin_support_tokens(const Plugin::Plugin* pl, Vec<Token>& toks, Vec<String>& strs);
void lex_c_runtime_extras(StringView runtime, LexResult& lx, Vec<Token>& dst);
void lex_lazy_body(LexResult& lx, u32 idx, Vec<Token>& dst);
void decode_lazy_tokens(LexResult& lx, const LexResult::LazySpan& sp, Vec<Token>& dst);
LexResult::LazySpan image_lazy_span(const LexResult& lx, u32 idx);


struct TokenBytes {
    alignas(Token) unsigned char b[sizeof(Token)];
    TokenBytes() {}
};
void prepend_support(LexResult& out, Vec<Token>& raw);
void find_collects(LexResult& out, Vec<Token>& raw, Vec<TokenBytes>& store);
void find_plugin_attributes(LexResult& out, Vec<Token>& raw, Vec<TokenBytes>& store);
}

}  // extern "C++"
