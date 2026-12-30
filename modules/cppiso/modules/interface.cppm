// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

// The text a compiled interface holds: what importers can observe of its unit. It stays the same, byte for byte, when
// only a function's body, comments or positions change, so a build system need not compile the importers again.

export module ftlc.cppiso.modules:interface;

import std.compat;
import ftlc.base;
import :unit;

export namespace Ftl {

// A function body in a source file, from its first character to its last: lines and columns count from 1.
struct BodyText {
    u32 line, col, end_line, end_col;
    bool out_of_class;
};

// What stands for the body of a definition out of its class, which could not become a declaration.
inline constexpr StringView omitted_body_mark = "__ftlc_omitted__";

// `src` with the bodies left out and its lines kept. A body stays when the text does not show its braces in balance
// (a macro wrote one) or holds a preprocessing directive.
inline String without_bodies(StringView src, const Vec<BodyText>& bodies) {
    String code = blank_non_code(src);
    Vec<usize> lines{0};
    for (usize k = 0; k < src.size(); ++k)
        if (src[k] == '\n') lines.push_back(k + 1);
    auto offset = [&](u32 line, u32 col) {
        return line && col && line <= lines.size() ? lines[line - 1] + col - 1 : src.size();
    };
    struct Range {
        usize from, to;
        bool out_of_class;
    };
    Vec<Range> ranges;
    for (const BodyText& b : bodies) {
        usize from = offset(b.line, b.col), to = offset(b.end_line, b.end_col);
        if (from >= to || to >= src.size() || code[to] != '}') continue;
        if (code[from] != '{' && code[from] != ':' && !StringView(code).substr(from).starts_with("try")) continue;
        int open = 0;
        bool plain = true;
        for (usize k = from; k <= to && plain; ++k) {
            if (code[k] == '{') ++open;
            else if (code[k] == '}') plain = --open >= 0;
            else if (code[k] == '\n') {
                usize word = code.find_first_not_of(" \t\r", k + 1);
                plain = word == String::npos || (code[word] != '#' && !StringView(code).substr(word).starts_with("%:"));
            }
        }
        if (plain && !open) ranges.push_back({from, to + 1, b.out_of_class});
    }
    sort(ranges, [](const Range& a, const Range& b) { return a.from < b.from; });
    String out;
    usize done = 0;
    for (const Range& r : ranges) {
        if (r.from < done) continue;
        out.append(src, done, r.from - done);
        if (r.out_of_class) out += ' ', out += omitted_body_mark;
        out += ';';
        out.append(std::count(src.begin() + r.from, src.begin() + r.to, '\n'), '\n');
        done = r.to;
    }
    out.append(src, done);
    return out;
}

// Cuts `text` at the `module :private;` that starts in `line` and `col`: importers cannot reach what follows. It stays
// if a conditional directive opened before it is still open.
inline void without_private_fragment(String& text, u32 line, u32 col) {
    String code = blank_non_code(text);
    usize at = 0;
    for (u32 k = 1; k < line && at != String::npos; ++k) at = code.find('\n', at), at += at != String::npos;
    if (!line || at == String::npos || !StringView(code).substr(min(at + col - 1, code.size())).starts_with("module")) return;
    at += col - 1;
    int open = 0;
    for (usize k = code.find('#'); k < at; k = code.find('#', k + 1)) {
        usize word = code.find_first_not_of(" \t", k + 1);
        if (word == String::npos) break;
        StringView directive = StringView(code).substr(word);
        if (directive.starts_with("if")) ++open;
        else if (directive.starts_with("endif")) --open;
    }
    if (!open) text.resize(at);
}

// `src` without its comments, indentation, runs of blanks and empty lines. Literals keep theirs.
inline String without_positions(StringView src) {
    String text(src);
    Vec<bool> literal(src.size());
    scan_non_code(
        src, [&](usize from, usize to) { blank_range(text, from, to); },
        [&](usize from, usize to) {
            for (usize k = from; k < to; ++k) literal[k] = true;
        });
    String out;
    out.reserve(text.size());
    for (usize k = 0; k < text.size(); ++k) {
        char c = text[k];
        if (literal[k]) out += c;
        else if (c == ' ' || c == '\t' || c == '\r') {
            if (!out.empty() && out.back() != ' ' && out.back() != '\n') out += ' ';
        } else if (c == '\n') {
            if (!out.empty() && out.back() == ' ') out.pop_back();
            // An empty line ends a spliced line, so it stays after `\`.
            if (!out.empty() && (out.back() != '\n' || (out.size() > 1 && out[out.size() - 2] == '\\'))) out += c;
        } else out += c;
    }
    return out;
}

}  // namespace Ftl
