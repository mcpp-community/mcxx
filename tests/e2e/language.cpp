// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

// Language rules that `mcpp` and its tests rely on. Each program prints what it computed.
import std;
import mcpplibs.mtest;
import mcpplibs.mtest.e2e;

using namespace mcpplibs::mtest;
using namespace std::chrono_literals;
namespace fs = std::filesystem;

namespace {

// [over.match.list]: an initializer-list constructor that the braces cannot convert to is not viable, so the
// braces are then the constructor's arguments. Here the elements are classes of the library.
constexpr std::string_view nested_braces = R"(#include <array>
#include <cstdio>
#include <initializer_list>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>
using Q = std::pair<int, int>;
struct S {
    int n;
    S(std::initializer_list<Q> l) : n(int(l.size())) {}
};
struct V {
    int n;
    V(std::initializer_list<std::vector<Q>> l) : n(0) { for (auto& v : l) n = n * 10 + int(v.size()); }
};
struct M {
    int n;
    M(std::initializer_list<std::map<int, std::string>> l) : n(0) { for (auto& m : l) n = n * 10 + int(m.size()); }
};
struct A {
    int n;
    A(std::initializer_list<std::array<Q, 2>> l) : n(int(l.size())) {}
};
struct O {
    int n;
    O(std::initializer_list<std::optional<Q>> l) : n(int(l.size())) {}
};
struct T {
    int n;
    T(std::initializer_list<std::tuple<std::pair<int, int>, std::string>> l) : n(int(l.size())) {}
};
struct Two {
    const char* which;
    explicit Two(std::initializer_list<std::pair<std::string_view, std::string_view>> = {}) : which("list") {}
    Two(int, std::initializer_list<std::pair<std::string_view, std::string_view>>) : which("two") {}
};
int main() {
    S s{{{1, 2}, {3, 4}, {5, 6}, {7, 8}}};
    S s2{{{1, 2}, {3, 4}}};
    S s3{{1, 2}, {3, 4}, {5, 6}};
    V v{{{1, 2}, {3, 4}}, {{5, 6}}};
    M m{{{1, "a"}, {2, "b"}}, {{3, "c"}}};
    A a{{{{1, 2}, {3, 4}}}, {{{5, 6}, {7, 8}}}};
    O o{{{1, 2}}, {{3, 4}}, {}};
    T t{{{1, 2}, "x"}, {{3, 4}, "y"}};
    Two two{{{"a", "1"}, {"b", "2"}, {"c", "3"}, {"d", "4"}}};
    Two two2{{{"a", "1"}, {"b", "2"}}};
    std::vector<std::pair<Q, Q>> w{{{1, 2}, {3, 4}}, {{5, 6}, {7, 8}}};
    std::printf("%d %d %d %d %d %d %d %d %s %s %zu\n", s.n, s2.n, s3.n, v.n, m.n, a.n, o.n, t.n, two.which, two2.which, w.size());
}
)";

// std::to_underlying takes enumerations only, so a requires-expression can ask whether a value is one.
constexpr std::string_view enum_only = R"(#include <algorithm>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>
enum class E : unsigned char { a = 3 };
struct S {};
template <class T> const char* kind(const T& v) {
    if constexpr (requires { std::to_underlying(v); }) return "enum";
    else return "other";
}
int main() {
    std::vector<int> x;
    std::printf("%s %s %s %d\n", kind(E::a), kind(x), kind(S{}), int(std::to_underlying(E::a)));
}
)";

// A pointer to a member of a class that is named through decltype and a member type.
constexpr std::string_view nested_member = R"(#include <algorithm>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>
int main() {
    const std::vector<std::pair<std::string, int>> env{{"a", 1}, {"b", 2}};
    const auto at = std::ranges::find(env, "b", &decltype(env)::value_type::first);
    auto m = &decltype(env)::value_type::second;
    std::printf("%d %d\n", at->second, env[0].*m);
}
)";

// What an unevaluated operand asks of a copy or a move has one answer however often it is asked, also for a class that
// is a member of another one.
constexpr std::string_view repeated_copies = R"(#include <cstdio>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct Plain { int a; std::string s; };
struct Throwing {
    Throwing() = default;
    Throwing(const Throwing&) noexcept(false) {}
    Throwing& operator=(const Throwing&) noexcept(false) { return *this; }
};
struct Wrap { Throwing t; std::string s; };
struct Wrap2 { Wrap w; Plain p; };
struct Outer { Wrap2 a; Plain p; std::vector<Plain> v; };
struct MoveOnly {
    MoveOnly() = default;
    MoveOnly(MoveOnly&&) noexcept = default;
    MoveOnly& operator=(MoveOnly&&) noexcept = default;
};
struct Holder { MoveOnly m; std::string s; };
struct Holder2 { Holder h; Plain p; };
template <class T> void ask(const char* name) {
    std::printf("%s", name);
    if constexpr (std::is_copy_assignable_v<T>) {
        T* p = nullptr;
        const T* c = nullptr;
        std::printf(" %d%d%d", noexcept(*p = *c), noexcept(*p = std::move(*p)), noexcept(T(*c)));
    }
    std::printf(" %d%d %d%d%d%d\n", requires(T& a) { T(a); }, requires(T& a, const T& b) { a = b; },
                std::is_nothrow_copy_constructible_v<T>, std::is_nothrow_move_constructible_v<T>,
                std::is_nothrow_copy_assignable_v<T>, std::is_nothrow_swappable_v<T>);
}
// An assignment gives an lvalue also when what is assigned to is not one.
template <class T> void kinds() {
    using L = decltype(std::declval<T&>() = std::declval<const T&>());
    using R = decltype(std::declval<T>() = std::declval<const T&>());
    using C = decltype(T(std::declval<const T&>()));
    std::printf("%d%d%d\n", std::is_lvalue_reference_v<L>, std::is_lvalue_reference_v<R>, std::is_reference_v<C>);
}
int main() {
    for (int round = 0; round < 2; ++round) {
        ask<Plain>("Plain"), ask<Wrap>("Wrap"), ask<Wrap2>("Wrap2"), ask<Outer>("Outer");
        ask<MoveOnly>("MoveOnly"), ask<Holder>("Holder"), ask<Holder2>("Holder2");
        kinds<Plain>(), kinds<Wrap>(), kinds<Outer>();
    }
}
)";

// C gives each unit its own types: two headers may name different anonymous structs alike, as liblzma's encoder and
// decoder do. A function passed through a pointer from one unit to another must still be reached.
constexpr std::pair<std::string_view, std::string_view> same_name_units[] = {
    {"encoder.c", R"(typedef struct { long before; long size; } options;
long encoder_size(const options* o) { return o->size; }
)"},
    {"decoder.h", R"(typedef struct { int size; } options;
typedef int (*init_fn)(options*);
int run(init_fn f);
)"},
    {"caller.c", R"(#include <stdio.h>
#include "decoder.h"
static int init(options* o) { o->size = 42; return 3; }
int main(void) { printf("%d\n", run(&init)); return 0; }
)"},
    {"callee.c", R"(#include "decoder.h"
int run(init_fn f) { options o = {1}; int r = f(&o); return r * 100 + o.size; }
)"},
};

std::string run_c_units() {
    const fs::path dir = temp_dir() / "same-name";
    fs::create_directories(dir);
    for (const auto& [name, text] : same_name_units) std::ofstream(dir / name, std::ios::binary) << text;
    // The unit that passes the function comes before the one that calls it.
    const auto built = e2e::run({.argv = {e2e::program("mcxx"), "-std=c11", "encoder.c", "caller.c", "callee.c", "-o",
                                          "app"},
                                 .cwd = dir, .env = {{"FTLC_NOCACHE", "1"}}, .timeout = 120s});
    expect(fatal(e2e::succeeded(built))) << built.err;
    return e2e::run({.argv = {(dir / "app").string()}, .cwd = dir, .timeout = 120s}).out;
}

// A header declares under its new name what a macro renames, as libarchive's configuration renames `umask` for a
// wrapper of its own: the new name is another function, never the library's.
std::string run_renamed_library() {
    const fs::path dir = temp_dir() / "renamed-library";
    fs::create_directories(dir);
    std::ofstream(dir / "wrap.c", std::ios::binary) << R"(#include <sys/stat.h>
#include <sys/types.h>
int calls;
mode_t wrapped_umask(mode_t m) { ++calls; return umask(m); }
)";
    std::ofstream(dir / "main.c", std::ios::binary) << R"(#define umask wrapped_umask
#define getpid own_getpid
#define strlen own_strlen
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
extern int calls;
int (*pid)(void) = getpid;
int own_getpid(void) { return 42; }
unsigned long own_strlen(const char* s) { return 7; }
int main(void) {
    mode_t before = umask(022);
    mode_t now = umask(before);
    printf("%o %d %d %d %d\n", (unsigned)now, calls, getpid(), pid(), (int)strlen("x"));
}
)";
    const auto built = e2e::run({.argv = {e2e::program("mcxx"), "wrap.c", "main.c", "-o", "app"}, .cwd = dir,
                                 .env = {{"FTLC_NOCACHE", "1"}}, .timeout = 120s});
    expect(fatal(e2e::succeeded(built))) << built.err;
    return e2e::run({.argv = {(dir / "app").string()}, .cwd = dir, .timeout = 120s}).out;
}

// Each unit has its own statics, however the units are ordered: of a header that every unit reads again (mutable.h), of
// one a link reads once for all of them (constant.h), and those in the unnamed namespaces of the units' own files.
std::string run_header_statics(std::vector<std::string> units) {
    const fs::path dir = temp_dir() / "header-statics";
    fs::create_directories(dir);
    std::ofstream(dir / "mutable.h") << R"(#pragma once
static int plain;
static int target;
static int* pointer = &target;
static int table[4] = {1, 2, 3, 4};
static int* into_table = &table[2];
)";
    std::ofstream(dir / "constant.h") << R"(#pragma once
constexpr int k = 5;
constexpr char text[] = "abc";
constexpr int q = 7;
namespace { constexpr int hidden = 3; }
template <const int& R> int* by_ref() { static int n; return &n; }
)";
    // The functions are declared in main.cpp, not in a header: one declared in a header counts as the header's code.
    std::ofstream(dir / "seen.h") << "#pragma once\nstruct Seen { const int* k; const char* text; int* ref; const int* hidden; };\n";
    const std::string head = "#include \"mutable.h\"\n#include \"constant.h\"\n#include \"seen.h\"\n";
    std::ofstream(dir / "a.cpp") << head << R"(
namespace { int local = 100; }
int a() { plain = 1; *pointer = 10; *into_table = 30; return plain + target + table[2] + local++; }
Seen a_seen() { return {&k, text, by_ref<q>(), &hidden}; }
)";
    std::ofstream(dir / "b.cpp") << head << R"(
void b() { target = 5; *into_table = 8; }
Seen b_seen() { return {nullptr, nullptr, by_ref<q>(), nullptr}; }
)";
    std::ofstream(dir / "c.cpp") << head << R"(
namespace { long local = 200; }
int c() {
    int before = plain + target + table[2];
    target = 3;
    table[2] = 4;
    return before * 100 + *pointer * 10 + *into_table + int(local++);
}
Seen c_seen() { return {&k, text, by_ref<q>(), &hidden}; }
)";
    std::ofstream(dir / "d.cpp") << head << "int d() { return *pointer + *into_table + plain; }\n";
    std::ofstream(dir / "main.cpp") << "#include <cstdio>\n" << head << R"(
Seen a_seen(), b_seen(), c_seen();
int a(), c(), d();
void b();
int main() {
    const int x = a();
    b();
    const int y = c();
    const Seen s = a_seen(), t = b_seen(), u = c_seen();
    std::printf("%d %d %d %d, shared %d %d %d %d %d %d\n", x, y, d(), target + plain + *pointer, s.k == u.k,
                s.text == u.text, s.ref == t.ref, s.ref == u.ref, u.k == &k, s.hidden == u.hidden);
}
)";
    std::vector<std::string> argv{e2e::program("mcxx"), "-std=c++23", "-O2"};
    argv.append_range(units);
    argv.append_range(std::array<std::string, 2>{"-o", "app"});
    const auto built = e2e::run({.argv = argv, .cwd = dir, .env = {{"FTLC_NOCACHE", "1"}}, .timeout = 120s});
    expect(fatal(e2e::succeeded(built))) << built.err;
    return e2e::run({.argv = {(dir / "app").string()}, .cwd = dir, .timeout = 120s}).out;
}

// Each file's templates with internal linkage are its own, their explicit specializations too.
std::string run_unit_templates(std::vector<std::string> units) {
    const fs::path dir = temp_dir() / "unit-templates";
    fs::create_directories(dir);
    const auto unit = [](std::string_view name, int n) {
        return std::format("template <class T> static int f() {{ return 0; }}\n"
                           "template <> int f<int>() {{ return {0}; }}\n"
                           "namespace {{ template <class T> int g() {{ return 0; }} template <> int g<int>() {{ return {0}; }} }}\n"
                           "template <class T> static int h() {{ return {0}; }}\n"
                           "int {1}() {{ return f<int>() * 100 + g<int>() * 10 + h<int>(); }}\n",
                           n, name);
    };
    std::ofstream(dir / "a.cpp") << unit("a", 1);
    std::ofstream(dir / "b.cpp") << unit("b", 2);
    std::ofstream(dir / "main.cpp") << "#include <cstdio>\nint a(), b();\nint main() { std::printf(\"%d %d\\n\", a(), b()); }\n";
    std::vector<std::string> argv{e2e::program("mcxx"), "-std=c++23"};
    argv.append_range(units);
    argv.append_range(std::array<std::string, 2>{"-o", "app"});
    const auto built = e2e::run({.argv = argv, .cwd = dir, .env = {{"FTLC_NOCACHE", "1"}}, .timeout = 120s});
    expect(fatal(e2e::succeeded(built))) << built.err;
    return e2e::run({.argv = {(dir / "app").string()}, .cwd = dir, .timeout = 120s}).out;
}

// A dependency scan names an embedded file without reading it, and finds the same module declarations; a build reads it.
void check_embed() {
    const fs::path dir = temp_dir() / "embed";
    fs::create_directories(dir);
    std::ofstream(dir / "data.bin", std::ios::binary) << "abc";
    std::ofstream(dir / "data.cppm", std::ios::binary) << R"(export module data;
export constexpr unsigned char bytes[] = {
#embed "data.bin"
};
)";
    std::ofstream(dir / "main.cpp", std::ios::binary) << R"(#include <cstdio>
import data;
int main() {
    int sum = 0;
    for (unsigned char b : bytes) sum += b;
    std::printf("%d\n", sum);
}
)";
    const auto ftlc = [&](std::vector<std::string> args) {
        std::vector<std::string> argv{e2e::program("mcxx"), "-std=c++23", "-fmodules"};
        argv.insert(argv.end(), args.begin(), args.end());
        const auto r = e2e::run({.argv = argv, .cwd = dir, .env = {{"FTLC_NOCACHE", "1"}}, .timeout = 120s});
        expect(fatal(e2e::succeeded(r))) << r.err;
        return r.out;
    };
    const std::string scan = ftlc({"-M", "-MM", "-fdeps-format=p1689r5", "-fdeps-file=data.ddi", "-fdeps-target=data.o",
                                   "-x", "c++", "-E", "data.cppm"});
    expect(scan.contains("data.bin")) << scan;
    std::ifstream ddi(dir / "data.ddi");
    const std::string rules{std::istreambuf_iterator<char>(ddi), {}};
    expect(rules.contains("\"data\"")) << rules;
    ftlc({"data.cppm", "main.cpp", "-o", "app"});
    expect(eq(e2e::run({.argv = {(dir / "app").string()}, .cwd = dir, .timeout = 120s}).out, std::string("294\n")));
}

// [class.base.init], [dcl.init.general]: `m({...})` passes the braced list to a constructor of m; only `m{...}`
// initializes m itself from it.
constexpr std::string_view braced_members = R"(#include <cstdio>
#include <initializer_list>
#include <string>
#include <vector>
struct O { int a = 1; int b = 2; };
struct P {
    explicit P(const O& o) : n(o.a * 10 + o.b) {}
    int n;
};
struct Q {
    Q() : n(3) {}
    Q(const O& o) : n(o.a * 100 + o.b) {}
    int n;
};
struct L {
    L(std::initializer_list<int> l) : n(int(l.size())) {}
    int n;
};
struct Agg { int x, y; };
struct Base {
    Base(const O& o) : v(o.a * 7 + o.b) {}
    int v;
};
struct All : Base {
    P paren, braces, empty_paren;
    Q q_paren, q_braces, q_empty_braces;
    L list;
    std::vector<int> vec;
    std::string str;
    Agg agg_paren, agg_braces;
    All(int x)
        : Base({x, 5}), paren({.a = x, .b = 2}), braces{{x, 3}}, q_paren({x, 6}), q_braces{O{x, 7}},
          empty_paren({}), q_empty_braces{}, list({1, 2, 3}), vec({4, 5}), str({'a', 'b'}), agg_paren({x, 8}), agg_braces{x, 9} {}
};
int main() {
    All a(2);
    std::printf("%d %d %d %d %d %d %d %d %zu %s %d %d\n", a.v, a.paren.n, a.braces.n, a.q_paren.n, a.q_braces.n,
                a.empty_paren.n, a.q_empty_braces.n, a.list.n, a.vec.size(), a.str.c_str(), a.agg_paren.y, a.agg_braces.y);
}
)";

// A directory_iterator is a range of itself, so the range algorithms take it, and so their iterator forms do.
constexpr std::string_view directory_range = R"(#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <iterator>
#include <string>
#include <vector>
namespace fs = std::filesystem;
int main() {
    fs::create_directories("d2/x");
    fs::create_directories("d2/y/z");
    std::error_code ec;
    const fs::directory_iterator links("d2", ec);
    auto exists = [](const auto& e) { return fs::exists(e.path()); };
    bool all = std::ranges::all_of(links, exists);
    long n = std::ranges::count_if(fs::directory_iterator("d2"), exists);
    long deep = std::ranges::count_if(fs::recursive_directory_iterator("d2"), exists);
    bool any = std::ranges::any_of(fs::directory_iterator("d2"), [](const auto& e) { return e.path().filename() == "y"; });
    fs::directory_iterator top("d2");
    auto found = std::ranges::find_if(top, [](const auto& e) { return e.path().filename() == "x"; });
    std::vector<std::string> names;
    for (const auto& e : fs::directory_iterator("d2")) names.push_back(e.path().filename().string());
    std::ranges::sort(names);
    bool iter_pair = std::ranges::all_of(names.begin(), names.end(), [](const auto& s) { return !s.empty(); });
    std::printf("%d %ld %ld %d %d %s %s %d\n", all, n, deep, any, found != fs::directory_iterator(), names[0].c_str(),
                names[1].c_str(), iter_pair);
}
)";

// A #line names the lines after it in its own file only, before and after an include that has its own.
void check_line_directives() {
    const fs::path dir = temp_dir() / "line-directives";
    fs::create_directories(dir);
    std::ofstream(dir / "h.h", std::ios::binary) << "int c = undefined_c;\n#line 50 \"inside.h\"\nint b = undefined_b;\n";
    std::ofstream(dir / "main.c", std::ios::binary)
        << "#line 100 \"virtual.c\"\n#include \"h.h\"\nint a = undefined_a;\nint main(void) { return a + b + c; }\n";
    const auto r = e2e::run({.argv = {e2e::program("mcxx"), "main.c", "-o", "app"}, .cwd = dir,
                             .env = {{"FTLC_NOCACHE", "1"}}, .timeout = 120s});
    expect(r.status != 0);
    for (const char* at : {"h.h:1:9: error", "inside.h:50:9: error", "virtual.c:101:9: error"})
        expect(r.err.contains(at)) << at << "\n" << r.err;
}

std::string run(std::string_view name, std::string_view source);

// [namespace.udir]: a function template found through a using-directive is the only declaration of its name, though
// std has an object or an alias of that name (`mtest` has `nothrow`).
constexpr std::string_view names_of_std = R"(#include <cstdio>
#include <memory>
#include <new>
#include <string>
#include <tuple>
#include <utility>
#define EACH(X) X(nothrow) X(ignore) X(piecewise_construct) X(allocator_arg) X(string) X(wstring)
namespace n {
#define DECLARE(name) template <class F> int name(F&& body) { return body(); }
EACH(DECLARE)
}
using namespace n;
int main() {
    int k = 0;
#define CALL(name) std::printf("%d ", name([&] { return ++k; }));
    EACH(CALL)
    std::printf("\n");
}
)";

// [except.ctor]: an exception destroys what was constructed and not destroyed, in reverse order, wherever it is thrown.
// Each site that may throw is made to throw in turn; the trace is what Clang prints.
constexpr std::string_view unwinding = R"(#include <cstdio>
#include <exception>
static int fuse = 0;
static void step() { if (fuse > 0 && --fuse == 0) throw 1; }
struct T {
    int n;
    explicit T(int k) : n(k) { step(); std::printf("+%d ", n); }
    ~T() { std::printf("-%d ", n); }
    const T& use() const { step(); return *this; }
};
// Its destructor may throw, so the destructor calls of a full expression have cleanups of their own; and it catches
// inside, so it runs with the pending exception set aside.
struct D {
    int n;
    explicit D(int k) : n(k) { step(); std::printf("+%d ", n); }
    ~D() noexcept(false) {
        try { throw 2; } catch (int) {}
        std::printf("-%d ", n);
        if (!std::uncaught_exceptions()) step();
    }
    int v() const { step(); return n; }
};
static void sink(const T&, const T&, const T&) { step(); }
static int body() {
    T a(1);
    sink(T(2).use(), T(3), T(4).use());
    int r = D(5).v() + D(6).v() + D(7).v();
    try {
        T b(8);
        sink(T(9), b, T(10).use());
        r += D(11).v();
    } catch (int) {
        std::printf("inner ");
        sink(a, T(12), a);
    }
    T c(13);
    sink(a, T(14).use(), c);
    return r;
}
int main() {
    for (int n = 1; n < 100; ++n) {
        fuse = n;
        try {
            int r = body();
            std::printf("= %d", r);
        } catch (int) {
            std::printf("caught");
        }
        std::printf("\n");
        if (fuse > 0) break;
    }
}
)";
constexpr std::string_view unwound = R"(caught
+1 -1 caught
+1 +2 -2 -1 caught
+1 +2 -2 -1 caught
+1 +2 +3 -3 -2 -1 caught
+1 +2 +3 +4 -4 -3 -2 -1 caught
+1 +2 +3 +4 -4 -3 -2 -1 caught
+1 +2 +3 +4 -4 -3 -2 -1 caught
+1 +2 +3 +4 -4 -3 -2 +5 -5 -1 caught
+1 +2 +3 +4 -4 -3 -2 +5 -5 -1 caught
+1 +2 +3 +4 -4 -3 -2 +5 +6 -6 -5 -1 caught
+1 +2 +3 +4 -4 -3 -2 +5 +6 -6 -5 -1 caught
+1 +2 +3 +4 -4 -3 -2 +5 +6 +7 -7 -6 -5 -1 caught
+1 +2 +3 +4 -4 -3 -2 +5 +6 +7 -7 -6 -5 -1 caught
+1 +2 +3 +4 -4 -3 -2 +5 +6 +7 -7 -6 -5 -1 caught
+1 +2 +3 +4 -4 -3 -2 +5 +6 +7 -7 -6 -5 -1 caught
+1 +2 +3 +4 -4 -3 -2 +5 +6 +7 -7 -6 -5 inner +12 -12 +13 +14 -14 -13 -1 = 18
+1 +2 +3 +4 -4 -3 -2 +5 +6 +7 -7 -6 -5 +8 -8 inner +12 -12 +13 +14 -14 -13 -1 = 18
+1 +2 +3 +4 -4 -3 -2 +5 +6 +7 -7 -6 -5 +8 +9 -9 -8 inner +12 -12 +13 +14 -14 -13 -1 = 18
+1 +2 +3 +4 -4 -3 -2 +5 +6 +7 -7 -6 -5 +8 +9 +10 -10 -9 -8 inner +12 -12 +13 +14 -14 -13 -1 = 18
+1 +2 +3 +4 -4 -3 -2 +5 +6 +7 -7 -6 -5 +8 +9 +10 -10 -9 -8 inner +12 -12 +13 +14 -14 -13 -1 = 18
+1 +2 +3 +4 -4 -3 -2 +5 +6 +7 -7 -6 -5 +8 +9 +10 -10 -9 -8 inner +12 -12 +13 +14 -14 -13 -1 = 18
+1 +2 +3 +4 -4 -3 -2 +5 +6 +7 -7 -6 -5 +8 +9 +10 -10 -9 +11 -11 -8 inner +12 -12 +13 +14 -14 -13 -1 = 18
+1 +2 +3 +4 -4 -3 -2 +5 +6 +7 -7 -6 -5 +8 +9 +10 -10 -9 +11 -11 -8 inner +12 -12 +13 +14 -14 -13 -1 = 29
+1 +2 +3 +4 -4 -3 -2 +5 +6 +7 -7 -6 -5 +8 +9 +10 -10 -9 +11 -11 -8 -1 caught
+1 +2 +3 +4 -4 -3 -2 +5 +6 +7 -7 -6 -5 +8 +9 +10 -10 -9 +11 -11 -8 +13 -13 -1 caught
+1 +2 +3 +4 -4 -3 -2 +5 +6 +7 -7 -6 -5 +8 +9 +10 -10 -9 +11 -11 -8 +13 +14 -14 -13 -1 caught
+1 +2 +3 +4 -4 -3 -2 +5 +6 +7 -7 -6 -5 +8 +9 +10 -10 -9 +11 -11 -8 +13 +14 -14 -13 -1 caught
+1 +2 +3 +4 -4 -3 -2 +5 +6 +7 -7 -6 -5 +8 +9 +10 -10 -9 +11 -11 -8 +13 +14 -14 -13 -1 = 29
)";

// The cleanups of a function's sites share their blocks: with many objects alive at once the code grows with their
// number, not with its square (400 of each took 5 to 10 MB of code).
void check_many_objects() {
    std::string source = "#include <cstdio>\n#include <vector>\n"
                         "static volatile int gone;\n"
                         "struct T { int n; explicit T(int k) : n(k) { if (k < 0) throw k; }\n"
                         "  T(const T& o) : n(o.n) { if (n < 0) throw n; } ~T() { gone = gone + n; }\n"
                         "  int v() const { if (n < 0) throw n; return n; } };\n";
    std::string temporaries = "int temporaries() { return 0", locals = "int locals() { int s = 0;\n",
                list = "int list() { std::vector<T> v{";
    for (int i = 1; i <= 400; ++i) {
        const std::string k = std::to_string(i);
        temporaries += " + T(" + k + ").v()";
        locals += "T a" + k + "(" + k + "); s += a" + k + ".v();\n";
        list += "T(" + k + "),";
    }
    source += temporaries + "; }\n" + locals + "return s; }\n" + list + "}; return int(v.size()); }\n"
              "int main() { try { int a = temporaries(), b = locals(), c = list();\n"
              "  std::printf(\"%d %d %d %d\\n\", a, b, c, int(gone)); } catch (int) { return 1; } }\n";
    expect(eq(run("many-objects", source), std::string("80200 80200 400 320800\n")));
    const auto size = fs::file_size(temp_dir() / "many-objects" / "app");
    expect(size < 1'000'000u) << size << " bytes";
}

std::string run(std::string_view name, std::string_view source) {
    const fs::path dir = temp_dir() / name;
    fs::create_directories(dir);
    std::ofstream(dir / "main.cpp", std::ios::binary) << source;
    const auto built = e2e::run({.argv = {e2e::program("mcxx"), "-std=c++23", "main.cpp", "-o", "app"}, .cwd = dir,
                                 .env = {{"FTLC_NOCACHE", "1"}}, .timeout = 120s});
    expect(fatal(e2e::succeeded(built))) << built.err;
    return e2e::run({.argv = {(dir / "app").string()}, .cwd = dir, .timeout = 120s}).out;
}

}  // namespace

E2E language{"language rules", [] {
    "braces around braces for a list of library classes"_test = [] {
        expect(eq(run("nested-braces", nested_braces), std::string("4 2 3 21 21 2 3 2 list list 2\n")));
    };
    "to_underlying is not there for what is not an enumeration"_test = [] {
        expect(eq(run("enum-only", enum_only), std::string("enum other other 3\n")));
    };
    "a member pointer through decltype and a member type"_test = [] {
        expect(eq(run("nested-member", nested_member), std::string("2 1\n")));
    };
    "a copy asked about more than once gets the same answer"_test = [] {
        const std::string round = "Plain 010 11 0101\nWrap 000 11 0000\nWrap2 000 11 0000\nOuter 000 11 0000\n"
                                  "MoveOnly 00 0101\nHolder 00 0101\nHolder2 00 0101\n110\n110\n110\n";
        expect(eq(run("repeated-copies", repeated_copies), round + round));
    };
    "#embed in a dependency scan and in a build"_test = [] { check_embed(); };
    "a braced list in the parentheses of a mem-initializer"_test = [] {
        expect(eq(run("braced-members", braced_members), std::string("19 22 23 206 207 12 3 3 2 ab 8 9\n")));
    };
    "range algorithms over a directory_iterator"_test = [] {
        expect(eq(run("directory-range", directory_range), std::string("1 2 3 1 1 x y 1\n")));
    };
    "a #line names the lines after it in its own file"_test = [] { check_line_directives(); };
    "a name that std declares too, through a using-directive"_test = [] {
        expect(eq(run("names-of-std", names_of_std), std::string("1 2 3 4 5 6 \n")));
    };
    "every throw destroys what is alive, newest first"_test = [] {
        expect(eq(run("unwinding", unwinding), std::string(unwound)));
    };
    "many objects alive at once make linear code"_test = [] { check_many_objects(); };
    "a library function that a macro renames is declared under the new name"_test = [] {
        expect(eq(run_renamed_library(), std::string("22 2 42 42 7\n")));
    };
    "each unit's statics of a header are its own"_test = [] {
        for (const auto& units : {std::vector<std::string>{"a.cpp", "b.cpp", "c.cpp", "d.cpp", "main.cpp"},
                                  std::vector<std::string>{"main.cpp", "d.cpp", "c.cpp", "b.cpp", "a.cpp"},
                                  std::vector<std::string>{"b.cpp", "d.cpp", "a.cpp", "main.cpp", "c.cpp"}})
            expect(eq(run_header_statics(units), std::string("141 534 3 0, shared 0 0 0 0 0 0\n")));
    };
    "each file's internal templates and specializations are its own"_test = [] {
        for (const auto& units : {std::vector<std::string>{"a.cpp", "b.cpp", "main.cpp"},
                                  std::vector<std::string>{"main.cpp", "b.cpp", "a.cpp"}})
            expect(eq(run_unit_templates(units), std::string("111 222\n")));
    };
    "a function pointer across C units that name different structs alike"_test = [] {
        expect(eq(run_c_units(), std::string("342\n")));
    };
}};
