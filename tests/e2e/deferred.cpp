// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

// Deferred checks (-fdefer-check) on the native target. Acceleration may change when something is reported, never
// what is accepted or the program built. The module tests (cts/modules.cpp) check that over every module case; these
// check what they do not: static libraries, what the link reports, a missing #include, what is checked again, what
// makes a unit stale, dependency files, and FTLC_ACCEL=off.
import std;
import mcpplibs.mtest;
import mcpplibs.mtest.e2e;

using namespace mcpplibs::mtest;
using namespace std::chrono_literals;
namespace fs = std::filesystem;

namespace {

const std::map<std::string, std::string> files{
    {"scale.h", "#define SCALE 3\n"},
    {"m.cppm", "module;\n#include \"scale.h\"\n#include <cstdio>\nexport module m;\n"
               "export int f(int x) { return x * SCALE; }\n"
               "export void say(int v) { std::printf(\"%d\\n\", v); }\n"},
    {"twice.cpp", "import m;\nint twice(int x) { return f(x) + f(x); }\n"},
    {"unused.cpp", "int unused_thing() { return 7; }\n"},
    {"main.cpp", "import m;\nint twice(int);\nint main() { say(twice(4)); }\n"},
    {"bad.cpp", "int bad() { return nope; }\n"},
    {"warns.cpp", "int warns() { int never; return 0; }\n"},
    {"calls.cpp", "int warns();\nint main() { return warns(); }\n"},
    // other.cpp lacks the #include that gives.cpp has: -c rejects it, and a link that only parses the whole program
    // does not notice when gives.cpp comes first.
    {"helper.h", "inline int helper() { return 0; }\n"},
    {"gives.cpp", "#include \"helper.h\"\nint other();\nint main() { return helper() + other(); }\n"},
    {"other.cpp", "int other() { return helper(); }\n"},
    // measure.cpp only declares a class that sized.cpp defines. No declaration is missing, so only the check of the
    // unit by itself notices.
    {"sized.cpp", "struct Shape { int sides; };\nint sized() { return 0; }\n"},
    {"measure.cpp", "struct Shape;\nint measure() { return sizeof(Shape); }\nint main() { return measure(); }\n"},
    // casts.cpp lacks <typeinfo> and holds.cpp <coroutine>, which asks.cpp includes. A program parsed as a whole has
    // the library headers of all its units, so only a check without asks.cpp notices.
    {"asks.cpp", "#include <coroutine>\n#include <typeinfo>\nint casts();\nint holds();\n"
                 "int main() { std::coroutine_handle<> h; return h || typeid(int).name()[0] == casts() + holds(); }\n"},
    {"casts.cpp", "int casts() { return typeid(int).name()[0] == 0; }\n"},
    {"holds.cpp", "int holds() { std::coroutine_handle<> h; return h ? 1 : 0; }\n"},
    // seen:u names V without importing :v. An instantiation finds what was parsed before it, so whether that is
    // noticed depends on the order of parsing, which has to be the one -c has.
    {"seen_v.cppm", "export module seen:v;\nexport struct V { int x; };\n"},
    {"seen_u.cppm", "export module seen:u;\nexport template <class T> struct A { V v; T t; };\n"},
    {"seen.cppm", "export module seen;\nexport import :u;\nexport import :v;\n"},
    {"seen_use.cpp", "module seen;\nint main() { A<int> a{}; return a.t + a.v.x; }\n"},
};
const std::vector<std::string> module_units{"m.cppm", "twice.cpp", "unused.cpp", "main.cpp"};

void write(const fs::path& path, std::string_view text) { std::ofstream(path, std::ios::binary) << text; }

std::string read(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

// A directory holding the sources, and FTLC run in it with `environment`.
struct Tree {
    fs::path dir;
    std::vector<std::pair<std::string, std::optional<std::string>>> environment{{"FTLC_NOCACHE", "1"},
                                                                              {"FTLC_ACCEL", std::nullopt}};

    explicit Tree(std::string_view name) : dir(temp_dir() / name) {
        fs::create_directories(dir);
        for (const auto& [file, text] : files) write(dir / file, text);
    }

    e2e::outcome run(std::vector<std::string> argv) const {
        return e2e::run({.argv = std::move(argv), .cwd = dir, .env = environment, .timeout = 120s});
    }

    e2e::outcome ftlc(std::vector<std::string> arguments) const {
        arguments.insert(arguments.begin(), e2e::program("mcxx"));
        return run(std::move(arguments));
    }

    static std::string object(std::string_view unit) { return std::string(unit.substr(0, unit.rfind('.'))) + ".o"; }

    e2e::outcome compile(const std::string& unit, std::vector<std::string> flags = {}) const {
        std::vector<std::string> arguments{"-std=c++23", "-fmodules", "-MMD"};
        arguments.append_range(flags);
        arguments.append_range(std::array<std::string, 4>{"-c", unit, "-o", object(unit)});
        return ftlc(arguments);
    }

    void compile_all(const std::vector<std::string>& units, const std::vector<std::string>& flags) const {
        for (const auto& unit : units) {
            const auto r = compile(unit, flags);
            expect(fatal(e2e::succeeded(r))) << [&] { return unit + ": " + r.err; };
        }
    }

    // The module program, linked from objects and again with a library: the two programs.
    std::array<std::string, 2> modules(const std::vector<std::string>& flags) const {
        compile_all(module_units, flags);
        expect(fatal(e2e::succeeded(run({"ar", "rcs", "libx.a", "twice.o", "unused.o"}))));
        const auto objects = ftlc({"m.o", "twice.o", "unused.o", "main.o", "-o", "from-objects"});
        expect(fatal(e2e::succeeded(objects))) << objects.err;
        const auto library = ftlc({"m.o", "main.o", "-L.", "-lx", "-o", "from-library"});
        expect(fatal(e2e::succeeded(library))) << library.err;
        for (const auto* program : {"from-objects", "from-library"})
            expect(eq(run({(dir / program).string()}).out, std::string("24\n"))) << program;
        return {read(dir / "from-objects"), read(dir / "from-library")};
    }

    // The files a dependency file names, without the tree's own path.
    std::set<std::string> dependencies(std::string_view unit) const {
        auto text = read((dir / object(unit)).replace_extension(".d"));
        std::ranges::replace(text, '\\', ' ');
        std::istringstream words(text);
        std::set<std::string> names;
        std::string word;
        words >> word;  // the target
        while (words >> word) names.insert(fs::path(word).filename().string());
        return names;
    }
};

bool rejected_at(const e2e::outcome& r, std::string_view where) { return r.status != 0 && r.err.contains(where); }

E2E deferred{"deferred checks", [] {
    "objects and libraries link the same programs with the same dependencies"_test = [] {
        const Tree checked("checked"), later("deferred");
        const auto a = checked.modules({}), b = later.modules({"-fdefer-check"});
        expect(a == b) << "the programs differ";
        for (const auto& unit : module_units)
            expect(checked.dependencies(unit) == later.dependencies(unit)) << unit;
    };
    "a changed header stops the link"_test = [] {
        const Tree tree("stale");
        tree.compile_all(module_units, {"-fdefer-check"});
        write(tree.dir / "scale.h", "#define SCALE 5\n");
        const auto r = tree.ftlc({"m.o", "twice.o", "unused.o", "main.o", "-o", "app"});
        expect(rejected_at(r, "compile it again")) << r.err;
    };
    "the link reports errors, from objects and from library members"_test = [] {
        const Tree tree("bad");
        tree.compile_all({"m.cppm", "twice.cpp", "main.cpp", "bad.cpp"}, {"-fdefer-check"});
        auto r = tree.ftlc({"m.o", "twice.o", "main.o", "bad.o", "-o", "bad"});
        expect(rejected_at(r, "bad.cpp:1:20: error")) << r.err;
        expect(e2e::succeeded(tree.run({"ar", "rcs", "libbad.a", "twice.o", "bad.o"})));
        r = tree.ftlc({"m.o", "main.o", "-L.", "-lbad", "-o", "bad"});
        expect(rejected_at(r, "bad.cpp:1:20: error")) << r.err;
    };
    "FTLC_ACCEL=off checks at once"_test = [] {
        Tree tree("off");
        tree.environment[1].second = "off";
        const auto r = tree.compile("bad.cpp", {"-fdefer-check"});
        expect(rejected_at(r, "bad.cpp:1:20: error")) << r.err;
    };
}};

E2E warnings{"the link applies the warning options of each unit", [] {
    struct Flags {
        std::string name;
        std::vector<std::string> flags;
        bool fails;
        std::string said;
    };
    for (const auto& f : {Flags{"-Wall", {"-Wall"}, false, "warning: unused variable"},
                          Flags{"-Wall -Werror", {"-Wall", "-Werror"}, true, "error: unused variable"},
                          Flags{"-w", {"-w"}, false, ""}})
        test{f.name} = [f] {
            const Tree tree("warned");
            auto flags = f.flags;
            flags.push_back("-fdefer-check");
            tree.compile_all({"warns.cpp"}, flags);
            tree.compile_all({"calls.cpp"}, {"-fdefer-check"});
            const auto r = tree.ftlc({"warns.o", "calls.o", "-o", "warned"});
            expect((r.status != 0) == f.fails) << r.err;
            expect(f.said.empty() ? !r.err.contains("never") : r.err.contains(f.said)) << r.err;
        };
}};

E2E missing_include{"a missing #include that another unit supplies", [] {
    for (const auto& [mode, rejected] : {std::pair{"-fdefer-check", true}, std::pair{"-fdefer-check=fast", false}})
        test{mode} = [mode, rejected] {
            const Tree tree("t");
            tree.compile_all({"gives.cpp", "other.cpp"}, {mode});
            const auto r = tree.ftlc({"gives.o", "other.o", "-o", "app"});
            expect((r.status != 0) == rejected) << r.err;
            expect(r.err.contains("other.cpp:1:22: error") == rejected) << r.err;
        };
}};

E2E completed_elsewhere{"what only another unit completes", [] {
    for (const auto& [mode, rejected] : {std::pair{"-fdefer-check", true}, std::pair{"-fdefer-check=fast", false}})
        test{mode} = [mode, rejected] {
            const Tree tree("t");
            tree.compile_all({"sized.cpp", "measure.cpp"}, {mode});
            write(tree.dir / "app", "old");
            const auto r = tree.ftlc({"sized.o", "measure.o", "-o", "app"});
            expect((r.status != 0) == rejected) << r.err;
            expect(r.err.contains("measure.cpp:2:") == rejected) << r.err;
            expect((read(tree.dir / "app") == "old") == rejected) << "a link whose checks fail writes no output";
        };
}};

E2E library_elsewhere{"a library header that only another unit includes", [] {
    const Tree tree("t");
    tree.compile_all({"asks.cpp", "casts.cpp", "holds.cpp"}, {"-fdefer-check"});
    const auto r = tree.ftlc({"asks.o", "casts.o", "holds.o", "-o", "app"});
    expect(r.status != 0);
    expect(r.err.contains("casts.cpp:1:")) << r.err;
    expect(r.err.contains("holds.cpp:1:")) << r.err;
}};

E2E parse_order{"a template that names what its unit does not import", [] {
    const Tree tree("t");
    tree.compile_all({"seen_v.cppm", "seen_u.cppm", "seen.cppm", "seen_use.cpp"}, {"-fdefer-check"});
    // :v is linked first; the check of seen_use.cpp parses :u first all the same.
    const auto r = tree.ftlc({"seen_v.o", "seen_u.o", "seen.o", "seen_use.o", "-o", "app"});
    expect(rejected_at(r, "seen_u.cppm:2:")) << r.err;
}};

// One summary is kept for each unit checked, and only a changed unit adds one.
E2E cached{"what passed is not checked again", [] {
    Tree tree("t");
    const auto cache = tree.dir.parent_path() / "cache";
    tree.environment = {{"FTLC_CACHE_DIR", cache.string()}, {"FTLC_NOCACHE", "0"}, {"FTLC_ACCEL", std::nullopt}};
    const auto kept = [&] {
        const auto checks = cache / "k";
        if (!fs::exists(checks)) return 0;
        return int(std::ranges::count_if(fs::recursive_directory_iterator(checks),
                                         [](const auto& e) { return e.is_regular_file(); }));
    };
    const auto link = [&] { return tree.ftlc({"m.o", "twice.o", "unused.o", "main.o", "-o", "app"}); };
    const auto change = [&](std::string_view text) {
        write(tree.dir / "unused.cpp", text);
        tree.compile_all({"unused.cpp"}, {"-fdefer-check"});
    };

    tree.compile_all(module_units, {"-fdefer-check"});
    auto r = link();
    expect(fatal(e2e::succeeded(r))) << r.err;
    r = link();
    expect(e2e::succeeded(r)) << r.err;
    expect(eq(kept(), 4)) << "one summary for each unit, kept once";

    change("int unused_thing() { return 8; }\n");
    r = link();
    expect(e2e::succeeded(r)) << r.err;
    expect(eq(kept(), 5)) << "only what changed is checked";

    change("int unused_thing() { return nope; }\n");
    expect(link().status != 0);
    r = link();
    expect(rejected_at(r, "nope")) << "a failure is not kept: " << r.err;
    expect(eq(kept(), 5));

    // With libraries the symbols are kept too, to choose members without checking again.
    change(files.at("unused.cpp"));
    expect(e2e::succeeded(tree.run({"ar", "rcs", "libx.a", "twice.o", "unused.o"})));
    for (int n = 1; n <= 2; ++n) {
        r = tree.ftlc({"m.o", "main.o", "-L.", "-lx", "-o", "from-library"});
        expect(fatal(e2e::succeeded(r))) << "with a library, link " << n << ": " << r.err;
        expect(eq(tree.run({(tree.dir / "from-library").string()}).out, std::string("24\n")));
    }
    r = tree.ftlc({"--cache=clear"});
    expect(e2e::succeeded(r)) << r.err;
    expect(eq(kept(), 0));
}};

}
