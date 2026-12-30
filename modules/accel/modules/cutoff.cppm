// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

// Early cutoff at the link. A link keeps what it wrote when its unit records differ from the last ones only where no
// position was read: in comments, and in the blanks and empty lines after the last line that __LINE__ or its like
// reached (:accel.positions). The link itself finds those lines, so instantiations count as well.

export module ftlc.driver:accel.cutoff;

import std.compat;
import ftlc.base;
import ftlc.sys;
import ftlc.codegen;
import ftlc.cppiso.modules;

export extern "C++" {

namespace Ftl::Accel {

inline constexpr u32 every_line = ~u32{0};

// Whether -Wimplicit-fallthrough may read a comment: it looks for "fall through" and its spellings.
inline bool comment_read(StringView comment) {
    for (usize k = 0; k + 4 <= comment.size(); ++k)
        if ((comment[k] | 0x20) == 'f' && (comment[k + 1] | 0x20) == 'a' && (comment[k + 2] | 0x20) == 'l'
            && (comment[k + 3] | 0x20) == 'l')
            return true;
    return false;
}

// `src` as a compile that reads no position after line `through` sees it: without the comments no warning reads;
// the lines up to `through` keep their columns, the ones after it lose indentation, runs of blanks, empty lines
// and the number of a #line. The name a #line gives stays, as __FILE__ reads it.
inline String position_free(StringView src, u32 through) {
    String text(src);
    Vec<bool> literal(src.size());
    scan_non_code(
        src,
        [&](usize from, usize to) {
            if (!comment_read(src.substr(from, min(to, src.size()) - from))) blank_range(text, from, to);
        },
        [&](usize from, usize to) {
            for (usize k = from; k < min(to, literal.size()); ++k) literal[k] = true;
        });
    String out;
    out.reserve(text.size());
    u32 line = 1;
    auto spliced = [&] { return out.size() > 1 && out.back() == '\n' && out[out.size() - 2] == '\\'; };
    for (usize k = 0; k < text.size(); ++k) {
        char c = text[k];
        bool keep = line <= through;
        if (literal[k]) {
            out += c;
            line += c == '\n';
        } else if (c == ' ' || c == '\t' || c == '\r') {
            // Indentation after `\` separates what the splice would join.
            if (keep) out += c;
            else if (!out.empty() && out.back() != ' ' && (out.back() != '\n' || spliced())) out += ' ';
        } else if (c == '\n') {
            while (!out.empty() && (out.back() == ' ' || out.back() == '\t' || out.back() == '\r') && !(k && literal[k - 1]))
                out.pop_back();
            // An empty line ends a spliced line, so it stays after `\`.
            if (keep || (!out.empty() && (out.back() != '\n' || spliced()))) out += c;
            ++line;
        } else if (!keep && c == '#' && (out.empty() || (out.back() == '\n' && !spliced()))
                   && StringView(text).substr(k).starts_with("#line ")) {
            usize digits = k + 6;
            while (digits < text.size() && text[digits] >= '0' && text[digits] <= '9') ++digits;
            if (digits == k + 6) out += c;
            else out += "#line", k = digits - 1;
        } else out += c;
    }
    return out;
}

// Calls `field` for each field of a unit record: lines "key size", each followed by the value and a line break.
// False when the text is not one.
inline bool record_fields(StringView record, auto&& field) {
    usize head = record.find('\n');
    if (!record.starts_with("ftlc-unit ") || head == StringView::npos) return false;
    record.remove_prefix(head + 1);
    while (!record.empty()) {
        usize sp = record.find(' '), nl = record.find('\n');
        if (sp == StringView::npos || nl == StringView::npos || sp > nl) return false;
        u64 n = 0;
        for (char c : record.substr(sp + 1, nl - sp - 1)) {
            if (c < '0' || c > '9') return false;
            n = n * 10 + u64(c - '0');
        }
        if (n >= record.size() - nl - 1) return false;
        field(record.substr(0, sp), record.substr(nl + 1, n));
        record.remove_prefix(nl + 1 + n + 1);
    }
    return true;
}

// The unit records in an object file or an archive of them. False for anything else a link reads, so that it is
// compared byte for byte.
inline bool unit_records(StringView file, Vec<StringView>& out) {
    if (!file.starts_with("!<arch>\n")) {
        if (file.starts_with("!<thin>\n")) return false;
        StringView record = Ftl::Backend::object_unit_section(file);
        if (record.empty()) return false;
        out.push_back(record);
        return true;
    }
    for (usize at = 8; at + 60 <= file.size();) {
        StringView name = file.substr(at, 16);
        usize size = 0;
        for (char c : file.substr(at + 48, 10))
            if (c >= '0' && c <= '9') size = size * 10 + usize(c - '0');
        usize left = file.size() - at - 60;
        if (!name.starts_with("/ ") && !name.starts_with("// ") && !name.starts_with("/SYM64/")) {
            StringView record = Ftl::Backend::object_unit_section(file.substr(at + 60, min(size, left)));
            if (record.empty()) return false;
            out.push_back(record);
        }
        if (size >= left) break;
        at += 60 + size + (size & 1);
    }
    return !out.empty();
}

// What a link compares a file of unit records by, when its record `k` reads no position after line `through[k]`.
// Empty when the file is not one, or has another number of records.
inline String link_identity(StringView file, const Vec<u32>& through) {
    Vec<StringView> records;
    if (!unit_records(file, records) || records.size() != through.size()) return {};
    Ftl::Hasher h;
    for (usize k = 0; k < records.size(); ++k) {
        bool ok = record_fields(records[k], [&](StringView key, StringView value) {
            h.field(key);
            // The lines counted are those of the text, so a #line before a position that is read stays where it is.
            if (key != "source" || through[k] == every_line) h.field(value);
            else h.field(position_free(value, through[k]));
        });
        if (!ok) return {};
        h.field("end");
    }
    return h.finish().hex();
}

// The value of a cache entry for such a file: its identity, and the lines it was taken through.
inline String cutoff_value(StringView file, const Vec<u32>& through) {
    String value = link_identity(file, through);
    if (value.empty()) return value;
    for (u32 t : through) value += " " + std::to_string(t);
    return value;
}

// What `file` has now of the identity that cutoff_value() recorded in `value`.
inline String cutoff_observe(StringView file, StringView value) {
    value = value.substr(0, value.find('@'));
    Vec<u32> through;
    for (usize at = value.find(' '); at != StringView::npos; at = value.find(' ', at + 1))
        through.push_back(u32(std::strtoul(String(value.substr(at + 1, 10)).c_str(), nullptr, 10)));
    return cutoff_value(file, through);
}

// Turns the Read entry of each unit file a link read into one that compares what the link read of it. A position in
// a file that no record names and no entry holds counts for every record. `all`: the link read positions that are
// not reported to :accel.positions, as for debug info or a diagnostic it printed.
inline void cut_off(Vec<Ftl::Track::Entry>& entries, const Positions& used, bool all) {
    struct File {
        usize entry = 0;
        String bytes, value;
        Vec<StringView> records;
        Vec<u32> through;
    };
    Vec<File> files;
    UnorderedSet<StringView> whole;  // read and compared byte for byte
    u64 work = 0;                    // about a nanosecond a byte
    for (usize k = 0; k < entries.size(); ++k) {
        const Ftl::Track::Entry& e = entries[k];
        if (e.kind != Ftl::Track::Read) continue;
        StringView p = e.path;
        struct stat st;
        if (!p.ends_with(".o") && !p.ends_with(".a") && !p.ends_with(".obj") && !p.ends_with(".lo"))
            whole.insert(p);
        else if (stat(e.path.c_str(), &st) == 0) files.push_back({k}), work += u64(st.st_size);
    }
    auto each = [&](auto&& fn) {
        Ftl::parallel_for(Ftl::iota_order(files.size()), work, [&](u32 k) { fn(files[k]); });
    };
    each([&](File& f) {
        const Ftl::Track::Entry& e = entries[f.entry];
        // Not the bytes that were linked: the entry stays as it is, and fails.
        if (!Ftl::read_regular_file(e.path, f.bytes)
            || Ftl::hash128(f.bytes).hex() != StringView(e.value).substr(0, e.value.find('@'))
            || !unit_records(f.bytes, f.records))
            f.records.clear();
    });
    UnorderedMap<StringView, Vec<u32*>> named;
    for (File& f : files) {
        f.through.assign(f.records.size(), all ? every_line : 0);
        for (usize r = 0; r < f.records.size(); ++r)
            record_fields(f.records[r], [&](StringView key, StringView value) {
                if (key == "path" || key == "file") named[value].push_back(&f.through[r]);
            });
    }
    u32 elsewhere = 0;
    for (const auto& [name, line] : used.last) {
        auto it = named.find(name);
        if (it != named.end())
            for (u32* through : it->second) *through = max(*through, line);
        else if (!whole.contains(name)) elsewhere = max(elsewhere, line);
    }
    each([&](File& f) {
        if (f.records.empty()) return;
        for (u32& through : f.through) through = max(through, elsewhere);
        f.value = cutoff_value(f.bytes, f.through);
    });
    for (File& f : files) {
        if (f.value.empty()) continue;
        Ftl::Track::Entry& e = entries[f.entry];
        String sig = Ftl::Track::stat_sig(e.path.c_str(), true);
        e.kind = Ftl::Track::Unit;
        e.value = sig.empty() ? std::move(f.value) : f.value + "@" + sig;
    }
}

}  // namespace Ftl::Accel

}  // extern "C++"
