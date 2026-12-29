// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

// The resident link (FTLC_RESIDENT=1, Linux). What a resident process links has to be what a link would have written,
// and what it cannot take over, the link does itself.
import std;
import mcpplibs.mtest;
import mcpplibs.mtest.e2e;

using namespace mcpplibs::mtest;
using namespace std::chrono_literals;
namespace fs = std::filesystem;

namespace {

void write(const fs::path& path, std::string_view text) { std::ofstream(path, std::ios::binary) << text; }

std::string read(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

// Three units, linked in this order: a resident process stops before the second or the third.
const std::map<std::string, std::string> files{
    {"s.h", "inline int scale() { return 3; }\n"},
    {"a.cpp", "#include <cstdio>\n#include <string>\nint b_value();\nint c_value();\nconst char* b_name();\nconst char* c_name();\n"
              "int main() {\n    std::string s = c_name();\n"
              "    std::printf(\"%d %d %s %s\\n\", b_value(), c_value(), b_name(), s.c_str());\n}\n"},
    {"b.cpp", "#include \"s.h\"\nint b_value() { return scale() + 1; }\nconst char* b_name() { return \"bee\"; }\n"},
    {"c.cpp", "int c_value() { return 100; }\nconst char* c_name() { return \"c\"; }\n"},
};
const std::array<std::string_view, 3> units{"a", "b", "c"};

struct Tree {
    fs::path dir, runtime;
    std::vector<std::string> flags;
    bool cached = false;  // with the link cache

    explicit Tree(std::string_view name, std::vector<std::string> f = {}) : dir(temp_dir() / name), flags(std::move(f)) {
        // A socket's path is short, and temp_dir() may not be.
        runtime = "/tmp/ftlc-resident-" + std::to_string(std::random_device{}());
        fs::create_directories(dir);
        fs::create_directories(runtime);
        fs::permissions(runtime, fs::perms::owner_all);
        for (const auto& [file, text] : files) write(dir / file, text);
    }
    ~Tree() {
        std::error_code ignored;
        fs::remove_all(runtime, ignored);  // the resident processes see their sockets gone and exit
    }

    e2e::outcome ftlc(std::vector<std::string> arguments, bool resident = false, std::string jobs = "") const {
        arguments.insert(arguments.begin(), e2e::program("mcxx"));
        std::vector<std::pair<std::string, std::optional<std::string>>> environment{
            {"FTLC_NOCACHE", cached ? std::nullopt : std::optional<std::string>("1")},
            {"FTLC_CACHE_DIR", (dir / "cache").string()},
            // Nothing is cached while an FTLC_ variable that FTLC does not know is set, as the test runner's are.
            {"FTLC_CACHE", std::nullopt},
            {"FTLC_TEST_CLANG", std::nullopt},
            {"FTLC_TEST_MCPP", std::nullopt},
            {"XDG_RUNTIME_DIR", runtime.string()},
            {"FTLC_RESIDENT", resident ? std::optional<std::string>("1") : std::nullopt},
            {"FTLC_RESIDENT_LOG", (dir / "log").string()},
            {"FTLC_RESIDENT_TIMEOUT", "30"},
            {"FTLC_JOBS", jobs.empty() ? std::nullopt : std::optional<std::string>(jobs)},
            // A variable that changes from one command to the next, as a build tool's do.
            {"BUILD_RUN", std::to_string(std::random_device{}())}};
        return e2e::run({.argv = std::move(arguments), .cwd = dir, .env = environment, .timeout = 120s});
    }

    void compile(std::string_view unit, std::vector<std::string> extra = {}) const {
        std::vector<std::string> arguments{"-std=c++23", "-O2"};
        arguments.append_range(flags);
        arguments.append_range(extra);
        arguments.append_range(std::array<std::string, 4>{"-c", std::string(unit) + ".cpp", "-o", std::string(unit) + ".o"});
        const auto r = ftlc(arguments);
        expect(fatal(e2e::succeeded(r))) << r.err;
    }

    e2e::outcome link(std::string_view out, bool resident, std::string jobs = "") const {
        std::vector<std::string> arguments{"-O2"};
        arguments.append_range(flags);
        arguments.append_range(std::array<std::string, 5>{"a.o", "b.o", "c.o", "-o", std::string(out)});
        return ftlc(arguments, resident, jobs);
    }

    // The lines of the log that end so.
    int logged(std::string_view what) const {
        std::istringstream lines(read(dir / "log"));
        int n = 0;
        for (std::string line; std::getline(lines, line);) n += line.ends_with(what);
        return n;
    }

    // Rewrites a unit, links resident, and checks the program against a link of the same objects from nothing.
    void edit(std::string_view unit, std::string_view text, std::string_view printed, std::string jobs = "") const {
        write(dir / (std::string(unit) + ".cpp"), text);
        compile(unit);
        check(printed, jobs);
    }

    void check(std::string_view printed, std::string jobs = "") const {
        const auto resident = link("app", true, jobs);
        expect(fatal(e2e::succeeded(resident))) << resident.err;
        const auto whole = link("whole", false);
        expect(fatal(e2e::succeeded(whole))) << whole.err;
        expect(read(dir / "app") == read(dir / "whole")) << "the programs differ: " << printed;
        const auto run = e2e::run({.argv = {(dir / "app").string()}, .cwd = dir, .timeout = 30s});
        expect(eq(run.out, std::string(printed))) << printed;
    }

    // A process has written what it did before the link it did it for ends.
    void did(std::string_view what, int n) const { expect(eq(logged(what), n)) << what << "\n" << read(dir / "log"); }

    // The objects, one link to record them, and one after a change of the last unit, which makes a resident process.
    void start() const {
        for (auto unit : units) compile(unit);
        check("4 100 bee c\n");
        write(dir / "c.cpp", "int c_value() { return 101; }\nconst char* c_name() { return \"c\"; }\n");
        compile("c");
        check("4 101 bee c\n");
        did("listens", 1);
    }
};

E2E resident{"resident link", [] {
    "a resumed link writes what a whole one would"_test = [] {
        for (const auto& flags : {std::vector<std::string>{}, std::vector<std::string>{"-g"}}) {
            const Tree tree(flags.empty() ? "resume" : "resume-g", flags);
            tree.start();
            tree.edit("c", "int c_value() { return 102; }\nconst char* c_name() { return \"c\"; }\n", "4 102 bee c\n");
            tree.edit("c",
                      "namespace { struct Shape { virtual ~Shape() = default; virtual int sides() const { return 4; } }; }\n"
                      "static int of(const Shape& s) { return s.sides(); }\n"
                      "int c_value() { return of(Shape{}) + __LINE__; }\n"
                      "const char* c_name() { return \"a longer name, with %s\"; }\n",
                      "4 7 bee a longer name, with %s\n");
            tree.edit("c", "int c_value() { return 103; }\nconst char* c_name() { return \"bee\"; }\n", "4 103 bee bee\n");
            tree.did("linked", 3);
        }
    };

    "the strings of the units after the stop are placed as a whole link places them"_test = [] {
        const Tree tree("strings");
        for (auto unit : units) tree.compile(unit);
        tree.check("4 100 bee c\n");
        const auto b = [](std::string_view name) {
            return "#include \"s.h\"\nint b_value() { return scale() + 1; }\nconst char* b_name() { return \"" + std::string(name)
                + "\"; }\n";
        };
        tree.edit("b", b("wasp"), "4 100 wasp c\n");
        tree.did("listens", 1);
        tree.edit("b", b("c"), "4 100 c c\n");
        tree.edit("b", b("hornet"), "4 100 hornet c\n");
        tree.did("linked", 2);
    };

    "the library's strings stay where a whole link puts them"_test = [] {
        const Tree tree("library");
        // String literals that the library's own bodies hold, reached from units before the stop and after it.
        write(tree.dir / "b.cpp", "#include <vector>\n#include <string>\n" + files.at("b.cpp")
                                      + "int b_first(const std::vector<int>& v) { return v.at(0) + std::stoi(\"1\"); }\n");
        const auto c = [](std::string_view value) {
            return "#include <vector>\n#include <string>\nint c_value() { std::vector<int> v{" + std::string(value)
                + "}; return v.at(0) + std::stoul(\"0\"); }\nconst char* c_name() { static std::string s = std::to_string(1.5f); return \"c\"; }\n";
        };
        write(tree.dir / "c.cpp", c("100"));
        for (auto unit : units) tree.compile(unit);
        tree.check("4 100 bee c\n");
        tree.edit("c", c("101"), "4 101 bee c\n");
        tree.did("listens", 1);
        tree.edit("c", c("102"), "4 102 bee c\n");
        tree.did("linked", 1);
    };

    "a change before the stop is linked whole"_test = [] {
        const Tree tree("before");
        tree.start();
        tree.edit("b", "#include \"s.h\"\nint b_value() { return scale() + 2; }\nconst char* b_name() { return \"bee\"; }\n",
                  "5 101 bee c\n");
        tree.did("could not link: exits", 1);
    };

    "a changed header, a changed flag and another FTLC variable are linked whole"_test = [] {
        const Tree tree("changes");
        tree.start();
        write(tree.dir / "s.h", "inline int scale() { return 30; }\n");
        tree.compile("b");
        tree.check("31 101 bee c\n");
        tree.did("could not link: exits", 1);

        tree.edit("c", "int c_value() { return 102; }\nconst char* c_name() { return \"c\"; }\n", "31 102 bee c\n");
        tree.compile("b", {"-fwrapv"});
        tree.edit("c", "int c_value() { return 103; }\nconst char* c_name() { return \"c\"; }\n", "31 103 bee c\n");
        tree.did("a unit's flags changed", 1);

        tree.edit("c", "int c_value() { return 104; }\nconst char* c_name() { return \"c\"; }\n", "31 104 bee c\n");
        tree.edit("c", "int c_value() { return 105; }\nconst char* c_name() { return \"c\"; }\n", "31 105 bee c\n", "3");
        tree.did("another compiler or FTLC variable: exits", 1);
    };

    "the link cache keeps what a resident process links"_test = [] {
        Tree tree("cached");
        tree.cached = true;
        tree.start();
        const std::string c = "int c_value() { return 102; }\nconst char* c_name() { return \"c\"; }\n";
        tree.edit("c", c, "4 102 bee c\n");
        tree.did("linked", 1);
        write(tree.dir / "c.cpp", c + "// a comment\n");
        tree.compile("c");
        const auto r = tree.link("app", true);
        expect(fatal(e2e::succeeded(r))) << r.err;
        tree.did("linked", 1);
        const auto stats = tree.ftlc({"--cache=stats"});
        expect(stats.out.contains("hits             1 of")) << stats.out;
    };

    "a link that fails says why, as a whole link would"_test = [] {
        const Tree tree("fails");
        tree.start();
        write(tree.dir / "c.cpp", "int c_value() { return 1; }\n");
        tree.compile("c");
        const auto resident = tree.link("app", true);
        const auto whole = tree.link("app", false);
        expect(resident.status != 0 && whole.status != 0);
        expect(eq(resident.err, whole.err));
        tree.edit("c", "int c_value() { return 102; }\nconst char* c_name() { return \"c\"; }\n", "4 102 bee c\n");
    };
}};

}
