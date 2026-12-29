// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.

export module ftlc.front:parser;

import std.compat;
import ftlc.lex;
import ftlc.ir;
import :ast;

export extern "C++" {

namespace Ftl {

Program parse(LexResult& lx, usize user_start, bool cxx);
// Takes the parser stopped at a unit's end on with another lex of the same program, in which only the units it has not
// parsed may differ. Null where it did, with the program in `prog`; else why it cannot.
const char* resume_parse(LexResult& lx, usize user_start, bool cxx, Program& prog);

struct ParseSetup {
    const Vec<u8>* main_lines = nullptr;
    const Vec<u8>* foreign_lines = nullptr;
    const Vec<Pair<u32, u32>>* line_reads = nullptr;
    const Vec<Pair<u32, u32>>* foreign_reads = nullptr;
    const Vec<Vec<u32>>* unit_reads = nullptr;
    const Vec<Vec<u32>>* exact_reads = nullptr;
    const Vec<u8>* unit_langs = nullptr;
    const Vec<u8>* unit_hides_macros = nullptr;  // by unit: see Parser::macros_hidden
    const UnorderedMap<String, String>* missing_interfaces = nullptr;  // modules -c found no BMI for, and where
    usize c_lib_begin = 0, c_lib_end = 0;
    bool main_optional = false;
    // Set for a resident link: asked after each unit, with the number parsed. A process forked there may resume.
    void (*unit_done)(usize units) = nullptr;
    // For a parse that leaves units out: asked at the first token of each unit whether to parse it, and before a unit
    // ends whether the program ends there instead. Units are counted in the order they are parsed. Null: every unit.
    bool (*parse_unit)(void* data, usize unit) = nullptr;
    bool (*end_at_unit)(void* data, usize unit) = nullptr;
    void* unit_data = nullptr;
    usize units = 0;  // with parse_unit: how many there are
};
extern ParseSetup parse_setup;

void report_unused_functions(const Program& prog, const UnorderedSet<const Func*>& reached);
void report_inline_notes(const Program& prog, Vec<IR::InlineNote> notes);

void set_target_vector_bytes(int bytes);
// The message for an inline assembly statement that code generation found invalid at `at`.
const char* asm_invalid_message(u64 at);
extern int target_vector_bytes;
extern u64 target_isa_bits;
inline constexpr u64 isa_lowered = u64{1} << 63;
extern u64 (*target_attr_isa)(StringView spec);

}

}  // extern "C++"
