// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.

module ftlc.driver;

import std.compat;
import ftlc.sys;

extern "C++" {


long read_or_fail(int fd, char* to, usize n, const char* path) {
    for (;;) {
        long k = read(fd, to, n);
        if (k >= 0) return k;
        if (Ftl::Sys::error() != Ftl::Sys::EIntr) Ftl::fatal("cannot read '%s': %s", path, std::strerror(Ftl::Sys::error()));
    }
}

[[gnu::noinline]] void read_rest(int fd, String& s, long size, const char* path) {
    char buf[65536];
    for (long k; (size <= 0 || s.size() < usize(size)) && (k = read_or_fail(fd, buf, sizeof buf, path)) > 0;) {
        s.append(buf, usize(k));
        if (s.size() > (usize{1} << 31)) Ftl::fatal("'%s' is larger than 2 GiB", path);
    }
}

bool read_blocks(int fd, char* to, usize n) {
    constexpr usize block = usize{1} << 20;
    Atomic<bool> short_read{false};
    Ftl::parallel_for(Ftl::iota_order((n + block - 1) / block), n / 8 * Ftl::work_ns, [&](u32 k) {
        usize o = usize{k} * block, e = min(n, o + block);
        for (long r; o < e && (r = pread(fd, to + o, e - o, static_cast<off_t>(o))) > 0;) o += usize(r);
        if (o < e) short_read = true;
    });
    return !short_read;
}

String read_file(const char* path, StringView head) {
    bool std_in = path[0] == '-' && !path[1];
    int fd = std_in ? 0 : open(path, Ftl::Sys::ORdOnly);
    if (fd < 0) Ftl::fatal("cannot open '%s': %s", path, std::strerror(Ftl::Sys::error()));
    struct stat st;
    bool stat_ok = fstat(fd, &st) == 0;
    if (!std_in && stat_ok && Ftl::S_ISDIR(st.st_mode)) Ftl::fatal("'%s' is a directory", path);
    String s;
    long start = std_in ? lseek(fd, 0, Ftl::Sys::SeekCur) : 0;
    long size = stat_ok && Ftl::S_ISREG(st.st_mode) && start >= 0 ? st.st_size - start : -1;
    usize n = 0;
    if (i64{size} > i64{1} << 31) Ftl::fatal("'%s' is larger than 2 GiB", path);
    if (size > 0) {
        usize want = usize(size), h = head.size();
        s.reserve(h + want + 16384);
        Ftl::prefault(s.data(), h + want);
        s.resize_and_overwrite(h + want, [](char*, usize m) { return m; });
        std::memcpy(s.data(), head.data(), h);
        char* to = s.data() + h;
        if (!std_in && want >= usize{4} << 20 && Ftl::jobs() > 1) {
            if (read_blocks(fd, to, want)) n = want;
            lseek(fd, static_cast<off_t>(n), Ftl::Sys::SeekSet);
        }
        for (long k; n < want && (k = read_or_fail(fd, to + n, want - n, path)) > 0;) n += usize(k);
        s.resize(h + n);
    } else {
        s = head;
    }
    if (size <= 0 || n < usize(size)) read_rest(fd, s, size > 0 ? size + long(head.size()) : size, path);
    if (!std_in) close(fd);
    if (std_in) Ftl::Track::uncacheable("the input is standard input");
    else Ftl::Track::read(path, StringView(s).substr(head.size()));
    return s;
}

usize bom_size(const char* p, usize n) {
    return n >= 3 && u8(p[0]) == 0xEF && u8(p[1]) == 0xBB && u8(p[2]) == 0xBF
        ? 3
        : 0;
}

String read_source(const char* path, StringView head) {
    String s = read_file(path, head);
    const usize h = head.size();
    if (usize b = bom_size(s.data() + h, s.size() - h)) s.erase(h, b);
    if (s.size() >= h + 2 && s[h] == '#' && s[h + 1] == '!')
        for (usize i = h; i < s.size() && s[i] != '\n'; ++i) s[i] = ' ';
    return s;
}

template <class F>
bool read_small_file(const char* path, F&& space) {
    int fd = open(path, Ftl::Sys::ORdOnly | Ftl::Sys::ONonblock | Ftl::Sys::OCloexec);
    if (fd < 0) return false;
    struct stat st;
    bool known = fstat(fd, &st) == 0;
    if (known && !Ftl::S_ISREG(st.st_mode) && !Ftl::S_ISCHR(st.st_mode)) {
        close(fd);
        Ftl::fatal("cannot include '%s': not a regular file", path);
    }
    usize want = known && Ftl::S_ISREG(st.st_mode) && st.st_size > 0 && st.st_size < (1 << 20) ? usize(st.st_size) : 0, n = 0;
    if (want) {
        char* buf = space(want);
        for (long k; n < want && (k = read(fd, buf + n, want - n)) > 0;) n += usize(k);
        if (n == want) Ftl::Track::read(path, StringView(buf, n));
    }
    close(fd);
    return want && n == want;
}

bool read_whole(const char* path, char* to, usize n) {
    int fd = open(path, Ftl::Sys::ORdOnly | Ftl::Sys::ONonblock | Ftl::Sys::OCloexec);
    if (fd < 0) return false;
    usize got = n >= usize{4} << 20 && Ftl::jobs() > 1 && read_blocks(fd, to, n) ? n : 0;
    for (long k; got < n && (k = read(fd, to + got, n - got)) > 0;) got += usize(k);
    close(fd);
    return got == n;
}

StringView read_included_file(const char* path, String& owned) {
    StringView got;
    if (read_small_file(path, [&](usize n) {
            char* buf = static_cast<char*>(Ftl::arena().alloc(n, 1));
            got = StringView(buf, n);
            return buf;
        }))
        return got.substr(bom_size(got.data(), got.size()));
    owned = read_source(path);
    return owned;
}

String (*included_text_filter)(StringView) = nullptr;
StringView read_included(const char* path, String& owned) {
    StringView s = read_included_file(path, owned);
    if (included_text_filter) owned = included_text_filter(s), s = owned;
    return s;
}

String canonical_path(const String& path) {
    String s = Ftl::real_path(path.c_str());
    if (s.empty()) {
        Ftl::Track::canon(path, "-");
        return path;
    }
    Ftl::Track::canon(path, s);
    return s;
}

String file_id(const String& path, usize* size) {
    Ftl::Track::probe(path);
    struct stat st;
    if (stat(path.c_str(), &st) != 0 || Ftl::S_ISDIR(st.st_mode)) return "";
    if (size && Ftl::S_ISREG(st.st_mode) && st.st_size > 0 && st.st_size < (i64{1} << 31)) *size = usize(st.st_size);
    return std::to_string(st.st_dev) + ':' + std::to_string(st.st_ino);
}
bool file_exists(const String& path) { return !file_id(path).empty(); }

}  // extern "C++"
