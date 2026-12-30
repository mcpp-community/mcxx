// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

// The `#line` marks filed by the file they stand in, so that a presumed position takes a search and not a walk back
// through every mark before it: a program of many generated units has thousands, and debug information asks for each
// row of each function.

export module ftlc.base:accel.line_marks;

import std.compat;
import :common;
import :containers;

export extern "C++" {

namespace Ftl::Accel {

// Raised when the marks or the line map are replaced.
inline u64 line_marks_generation = 1;

class LineMarkIndex {
public:
    // The last mark in `file` before `line`, or null. `file_of` gives the file a mark stands in. `marks` are in the
    // order of their lines, and only grow while the generation stays.
    const LineMark* before(const Vec<LineMark>& marks, u32 line, StringView file, auto&& file_of) {
        if (generation_ != line_marks_generation) by_file_.clear(), filed_ = 0, generation_ = line_marks_generation;
        for (; filed_ < marks.size(); ++filed_)
            by_file_[String(file_of(marks[filed_].from))].push_back(u32(filed_));
        auto found = by_file_.find(file);
        if (found == by_file_.end()) return nullptr;
        const Vec<u32>& at = found->second;
        auto k = std::lower_bound(at.begin(), at.end(), line,
                                  [&](u32 i, u32 l) { return marks[i].from < l; });
        return k == at.begin() ? nullptr : &marks[*(k - 1)];
    }

private:
    u64 generation_ = 0;
    usize filed_ = 0;
    StringMap<Vec<u32>> by_file_;
};

}

}  // extern "C++"
