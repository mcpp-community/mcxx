// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.

export module ftlc.ir:facts;

import std.compat;
import :ir;

export extern "C++" {

namespace Ftl::IR::Facts {

extern bool on;
void inlined(const Function& f, const Function& g, const Inst* c);
void not_inlined(const Function& f, const Function& g, const Inst* c, const char* why);
struct SizeRefusal {
    u32 callee, caller, caller_cap, limit, cold_limit;
    bool recursive, cold_site, in_loop;
};
void not_inlined(const Function& f, const Function& g, const Inst* c, const SizeRefusal& r);
void loops_seen(const Function& f);
void vectorized(const Function& f, const Block* header, const char* how);
void not_vectorized(const Function& f, const Block* header, const char* by, const char* why, const Inst* at);
void optimized(const Module& m, const Function& f);
void begin(const Module& m);
// The back end measures a function's machine code; the driver passes its measure in.
struct CodeSize {
    u32 bytes, frame, spills;
};
void write(const String& path, const Module& m, int level, CodeSize (*code_size)(const Function&));

}

}  // extern "C++"
