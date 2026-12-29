// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.

export module ftlc.lex:macros;

import std.compat;
import :lexer;

export extern "C++" {

namespace Ftl {

struct Macro {
    bool function_like = false;
    bool variadic = false;
    bool has_va_opt = false;
    bool has_paste = false;
    bool has_hash = false;
    bool plain = false;
    u32 reused = 0;
    u32 serial = 0;
    Vec<u32> params;
    Vec<Token> body;
    Vec<u8> info;
};
struct MacroTable {
    UnorderedMap<u32, Macro> map;
    struct Source {
        const u8* end;
        u32 nsym, str_base, lazy_base, nstr, nlazy;
        bool spellings, trusted;
    };
    struct Lazy {
        const u8* at;
        u32 sym;
        u16 src;
        bool taken;
    };
    Vec<Source> sources;
    Vec<Lazy> lazy;
    Vec<u64> lazy_bits;
    usize live = 0;
    const char* text_at = nullptr;
    LexResult* text_lx = nullptr;
    u32 text_line = 1;
    u8 predefined = 0;
    u8 ldbl = 0;
    bool text_hidden = false;
    u32 str_from = 0, str_to = 0;
    bool maybe_lazy(u32 sym) const {
        return (sym >> 6) < lazy_bits.size() && (lazy_bits[sym >> 6] >> (sym & 63) & 1);
    }
    Lazy* lazy_of(u32 sym) {
        Lazy* e = std::lower_bound(lazy.data(), lazy.data() + lazy.size(), sym,
                                   [](const Lazy& a, u32 s) { return a.sym < s; });
        return e != lazy.data() + lazy.size() && e->sym == sym && !e->taken ? e : nullptr;
    }
    [[gnu::noinline]] Macro* decode(u32 sym);
    static constexpr u16 text_src = 0xffff;
    void add_text(StringView text, LexResult& l, UnorderedSet<u32>& names);
    Macro* decode_text(u32 sym, const char* at);
    void show_text(bool on) {
        if (!text_at || on != text_hidden) return;
        text_hidden = !on;
        for (Lazy& e : lazy)
            if (e.src != text_src) continue;
            else if (on) e.taken = false, ++live;
            else live -= !e.taken, e.taken = true, map.erase(e.sym);
    }
    Macro* find(u32 sym) {
        auto it = map.find(sym);
        if (it != map.end()) return &it->second;
        return maybe_lazy(sym) ? decode(sym) : nullptr;
    }
    bool contains(u32 sym) { return map.contains(sym) || (maybe_lazy(sym) && lazy_of(sym)); }
    void drop_lazy(u32 sym) {
        if (maybe_lazy(sym))
            if (Lazy* e = lazy_of(sym)) e->taken = true, --live;
    }
    u32 busy = 0;
    struct Retired {
        Vec<UnorderedMap<u32, Macro>::node_type> v;
        Retired() = default;
        Retired(const Retired&) {}
        Retired& operator=(const Retired&) { return *this; }
    } retired;
    void retire(u32 sym) {
        if (busy) [[unlikely]]
            if (auto nh = map.extract(sym)) retired.v.push_back(std::move(nh));
    }
    Macro& operator[](u32 sym) {
        drop_lazy(sym);
        retire(sym);
        return map[sym];
    }
    void erase(u32 sym) {
        drop_lazy(sym);
        retire(sym);
        map.erase(sym);
    }
    usize size() const { return map.size() + live; }
    template <class F>
    void for_each_name(F f) const {
        for (auto& [sym, m] : map) f(sym);
        for (const Lazy& e : lazy)
            if (!e.taken) f(e.sym);
    }
    UnorderedMap<u32, Macro>& all() {
        for (Lazy& e : lazy)
            if (!e.taken) decode(e.sym);
        return map;
    }
};
}

}  // extern "C++"
