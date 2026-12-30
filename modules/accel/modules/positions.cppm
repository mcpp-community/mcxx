// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

// The lines of each file that a compile put into the program: __LINE__ and what else reads a position. Lines after the
// last one can move without changing what is compiled, which a link uses to keep its output (:accel.cutoff).

export module ftlc.base:accel.positions;

import std.compat;
import :common;
import :containers;

export extern "C++" {

namespace Ftl::Accel {

struct Positions {
    std::mutex mu;
    UnorderedMap<String, u32> last;  // by file name, as the line map has it
};

// Null unless a link that may keep its output is running.
inline Positions* positions = nullptr;

inline void position_used(const char* file, u32 line) {
    Positions* p = positions;
    if (!p) return;
    std::lock_guard<std::mutex> lock(p->mu);
    u32& last = p->last[file];
    last = std::max(last, line);
}

}  // namespace Ftl::Accel

}  // extern "C++"
