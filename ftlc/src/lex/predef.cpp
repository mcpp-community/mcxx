// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.

module;

#include "lex/keywords.def"

module ftlc.lex;

import std.compat;

extern "C++" {

namespace Ftl {

static const char* token_names[] = {
    "end of file", "identifier", "integer literal", "float literal", "char literal", "string literal", "(", ")", "{",
    "}", "[", "]", ";", ",", ".", "->", "?", ":", "::", "+", "-", "*", "/", "%", "&", "|", "^", "~", "!", "=", "<",
    ">", "<=", ">=", "==", "!=", "&&", "||", "<<", ">>", "++", "--", "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^=",
    "<<=", ">>=", "...", "#", "{...}", "preprocessing number",
#define X(name, text) text,
    FTL_KEYWORDS(X)
#undef X
    "#embed data", "literal",
};

static_assert(sizeof token_names / sizeof *token_names == usize(Tok::Count));
const char* token_name(Tok kind) { return token_names[int(kind)]; }

u32 first_ident_id = 0;
LexOptions lex_options;
bool x87_long_double = false;
bool c_before_c23 = false;
i64 c_stdc_version = 202311;
bool gnu89_inline = false;
bool fcommon = false;
const Vec<u8>* unit_contracts = nullptr;
const Vec<u8>* unit_common = nullptr;
Vec<Pair<String, String>> macro_prefix_map;
Vec<Pair<u32, String>> unit_base_files;
u32 first_non_keyword_sym() { return first_ident_id; }
void set_first_non_keyword_sym(u32 n) { first_ident_id = n; }

void init_keywords() {
    if (first_ident_id) return;
#define X(name, text) interner().intern(text);
    FTL_KEYWORDS(X)
#undef X
    first_ident_id = interner().size();
#define X(name, cls) interner().intern(#name);
#define K(id, text) interner().intern(text);
    FTL_KNOWN_SYMS(X, K)
#undef K
#undef X
    if (interner().size() != S_known_end) fatal("internal: a known name is a keyword or listed twice");
}

void put_utf8(String& out, u32 cp) {
    if (cp < 0x80) return void(out += char(cp));
    int more = cp < 0x800 ? 1 : cp < 0x10000 ? 2 : cp < 0x200000 ? 3 : 6;
    static constexpr u8 lead[] = {0, 0xC0, 0xE0, 0xF0};
    out += char(more == 6 ? 0xF8 : lead[more] | cp >> 6 * more);
    for (int sh = 6 * (more - 1); sh >= 0; sh -= 6) out += char(0x80 | ((cp >> sh) & 0x3F));
}

u32 decode_utf8(const char*& p, const char* end) {
    const char* s = p;
    u8 b = u8(*p++);
    int more = b >= 0xf8 ? 6 : b >= 0xf0 ? 3 : b >= 0xe0 ? 2 : b >= 0xc0 ? 1 : 0;
    u32 v = more == 6 ? 0 : more ? b & (0x3f >> more) : b;
    int k = 0;
    for (; k < more && p < end && (u8(*p) & 0xc0) == 0x80; ++k)
        v = (v << 6) | (u8(*p++) & 0x3f);
    if (k < more) return p = s + 1, b;
    return v;
}

}

}  // extern "C++"
