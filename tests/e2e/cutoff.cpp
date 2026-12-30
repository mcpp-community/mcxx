// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

// Early cutoff at the link: a link of object files keeps its output, and gives it again when what changed since holds
// no position the program reads. What it gives has to be what a link would have written.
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

std::string replaced(std::string text, std::string_view from, std::string_view to) {
    const auto at = text.find(from);
    expect(fatal(at != std::string::npos)) << from;
    return text.replace(at, from.size(), to);
}

// A directory with a cache of its own, and FTLC run in it.
struct Tree {
    fs::path dir;
    std::vector<std::pair<std::string, std::optional<std::string>>> environment;

    explicit Tree(std::string_view name) : dir(temp_dir() / name) {
        fs::create_directories(dir);
        // Nothing is cached while an FTLC_ variable that FTLC does not know is set, as the test runner's are.
        environment = {{"FTLC_CACHE_DIR", (dir / "cache").string()}, {"FTLC_NOCACHE", std::nullopt},
                       {"FTLC_CACHE", std::nullopt},                 {"FTLC_ACCEL", std::nullopt},
                       {"FTLC_TEST_CLANG", std::nullopt},            {"FTLC_TEST_MCPP", std::nullopt}};
    }

    e2e::outcome run(std::vector<std::string> argv) const {
        return e2e::run({.argv = std::move(argv), .cwd = dir, .env = environment, .timeout = 120s});
    }

    e2e::outcome ftlc(std::vector<std::string> arguments) const {
        arguments.insert(arguments.begin(), e2e::program("mcxx"));
        return run(std::move(arguments));
    }

    void compile(const std::string& unit, std::vector<std::string> flags = {}) const {
        std::vector<std::string> arguments{"-std=c++23", "-fmodules"};
        arguments.append_range(flags);
        arguments.append_range(std::array<std::string, 4>{"-c", unit, "-o", unit + ".o"});
        const auto r = ftlc(arguments);
        expect(fatal(e2e::succeeded(r))) << [&] { return unit + ": " + r.err; };
    }

    int hits() const {
        const auto r = ftlc({"--cache=stats"});
        const auto at = r.out.find("hits ");
        if (at == std::string::npos) return -1;
        std::istringstream words(r.out.substr(at + 5));
        int n = -1;
        words >> n;
        return n;
    }

    // Links the objects into `output`, and says whether the cache gave it.
    bool link(const std::vector<std::string>& objects, const std::string& output = "app") const {
        const int before = hits();
        auto arguments = objects;
        arguments.append_range(std::array<std::string, 2>{"-o", output});
        const auto r = ftlc(arguments);
        expect(fatal(e2e::succeeded(r))) << r.err;
        return hits() > before;
    }

    // What the program says, to either stream.
    std::string says(const std::string& program = "app") const {
        const auto r = run({(dir / program).string()});
        return r.out + r.err;
    }
};

const std::string head = "#include <cassert>\n#include <cstdio>\n#include <source_location>\n";

// A program that reads one position, with an edit that moves it.
struct Reader {
    std::string_view name, source, from, to;
};

const Reader readers[] = {
    {"__LINE__", "int main() {\n    std::printf(\"%d\\n\", __LINE__);\n}\n", "int main() {", "\nint main() {"},
    {"__LINE__ through a macro",
     "#define HERE() std::printf(\"%d\\n\", __LINE__)\nint main() {\n    HERE();\n}\n", "int main() {", "\nint main() {"},
    {"__builtin_LINE",
     "int line(int l = __builtin_LINE()) { return l; }\nint main() {\n    std::printf(\"%d\\n\", line());\n}\n",
     "int main() {", "\nint main() {"},
    {"__builtin_COLUMN",
     "int column(int c = __builtin_COLUMN()) { return c; }\nint main() {\n    std::printf(\"%d\\n\", column());\n}\n",
     "    std::printf", "        std::printf"},
    {"source_location",
     "unsigned at(std::source_location l = std::source_location::current()) { return l.line(); }\n"
     "int main() {\n    std::printf(\"%u\\n\", at());\n}\n",
     "int main() {", "\nint main() {"},
    {"a template instantiated at the link",
     "template <class T> unsigned at(T, std::source_location l = std::source_location::current()) {\n"
     "    return l.line();\n}\nint main() {\n    std::printf(\"%u\\n\", at(1));\n}\n",
     "int main() {", "\nint main() {"},
    {"assert", "int main(int argc, char**) {\n    assert(argc == 0);\n}\n", "int main(", "\nint main("},
    {"a line after #line", "#line 100\nint main() {\n    std::printf(\"%d\\n\", __LINE__);\n}\n", "int main() {",
     "\nint main() {"},
    {"the #line itself", "#line 100\nint main() {\n    std::printf(\"%d\\n\", __LINE__);\n}\n", "#line 100", "#line 200"},
};

E2E kept{"a link is kept until something it reads changes", [] {
    Tree tree("kept");
    const std::string source = head + "// about\nint main() {\n    std::printf(\"one\\n\");  // trailing\n}\n";
    write(tree.dir / "main.cpp", source);
    tree.compile("main.cpp");
    expect(!tree.link({"main.cpp.o"}));
    expect(tree.link({"main.cpp.o"})) << "nothing changed";

    fs::create_directories(tree.dir / "other");
    expect(tree.link({"main.cpp.o"}, "other/app")) << "a build system may name another directory";
    expect(eq(tree.says("other/app"), std::string("one\n")));

    write(tree.dir / "main.cpp", replaced(replaced(source, "// about", "// about all of it,\n// at length"),
                                          "    std::printf", "\n        std::printf"));
    tree.compile("main.cpp");
    expect(tree.link({"main.cpp.o"})) << "comments, indentation and empty lines";
    expect(eq(tree.says(), std::string("one\n")));

    write(tree.dir / "main.cpp", replaced(source, "one", "two"));
    tree.compile("main.cpp");
    expect(!tree.link({"main.cpp.o"})) << "a changed literal";
    expect(eq(tree.says(), std::string("two\n")));
}};

E2E empty_file{"a unit that includes /dev/null", [] {
    Tree tree("null");
    write(tree.dir / "main.cpp", "#include \"/dev/null\"\nint main() {}\n");
    tree.compile("main.cpp");
    expect(!tree.link({"main.cpp.o"}));
    expect(tree.link({"main.cpp.o"})) << "nothing changed";
}};

// A build system that splits a unit gives the second part a #line with the line it starts at.
E2E split{"a #line after the last position", [] {
    Tree tree("split");
    const std::string source = head +
        "int before() { return __LINE__; }\n#line 100 \"original.cpp\"\nconst char* file() { return __FILE__; }\n"
        "int main() { std::printf(\"%d %s\\n\", before(), file()); }\n";
    write(tree.dir / "main.cpp", source);
    tree.compile("main.cpp");
    expect(!tree.link({"main.cpp.o"}));
    const auto first = tree.says();

    write(tree.dir / "main.cpp", replaced(source, "#line 100", "#line 102"));
    tree.compile("main.cpp");
    expect(tree.link({"main.cpp.o"})) << "only the number, which nothing reads";
    expect(eq(tree.says(), first));

    write(tree.dir / "main.cpp", replaced(source, "original.cpp", "another.cpp"));
    tree.compile("main.cpp");
    expect(!tree.link({"main.cpp.o"})) << "the name is read";
    expect(tree.says().contains("another.cpp")) << tree.says();
}};

// A build system may compile a copy that starts by naming the original.
E2E renamed{"comments in a unit with #line", [] {
    Tree tree("renamed");
    const std::string source = "#line 1 \"original.cpp\"\n// about\nint main() {}\n";
    write(tree.dir / "main.cpp", source);
    tree.compile("main.cpp");
    expect(!tree.link({"main.cpp.o"}));
    write(tree.dir / "main.cpp", replaced(source, "// about", "// about it\n// all"));
    tree.compile("main.cpp");
    expect(tree.link({"main.cpp.o"}));
}};

E2E undone{"a change undone finds the output before it", [] {
    Tree tree("undone");
    const std::string source = head + "int main() { std::printf(\"one\\n\"); }\n";
    write(tree.dir / "main.cpp", source);
    tree.compile("main.cpp");
    expect(!tree.link({"main.cpp.o"}));
    for (const auto* text : {"two", "three"}) {
        write(tree.dir / "main.cpp", replaced(source, "one", text));
        tree.compile("main.cpp");
        expect(!tree.link({"main.cpp.o"})) << text;
    }
    write(tree.dir / "main.cpp", replaced(source, "one", "two"));
    tree.compile("main.cpp");
    expect(tree.link({"main.cpp.o"})) << "the one before the last";
    expect(eq(tree.says(), std::string("two\n")));
    write(tree.dir / "main.cpp", replaced(source, "one", "four"));
    tree.compile("main.cpp");
    expect(!tree.link({"main.cpp.o"}));
    write(tree.dir / "main.cpp", replaced(source, "one", "two"));
    tree.compile("main.cpp");
    expect(tree.link({"main.cpp.o"})) << "the one used last is kept longest";
    expect(eq(tree.says(), std::string("two\n")));
    write(tree.dir / "main.cpp", source);
    tree.compile("main.cpp");
    expect(!tree.link({"main.cpp.o"})) << "older ones are dropped";
    expect(eq(tree.says(), std::string("one\n")));
}};

E2E positions{"a position the program reads ends the cutoff", [] {
    for (const auto& reader : readers)
        test{std::string(reader.name)} = [reader] {
            Tree tree("positions");
            const std::string source = head + std::string(reader.source) + "// end\n";
            write(tree.dir / "main.cpp", source);
            tree.compile("main.cpp");
            expect(!tree.link({"main.cpp.o"}));
            const auto first = tree.says();

            write(tree.dir / "main.cpp", replaced(source, "// end", "\n\n// the very end"));
            tree.compile("main.cpp");
            expect(tree.link({"main.cpp.o"})) << "after the last position";
            expect(eq(tree.says(), first));

            write(tree.dir / "main.cpp", replaced(source, reader.from, reader.to));
            tree.compile("main.cpp");
            expect(!tree.link({"main.cpp.o"})) << "the position moved";
            const auto moved = tree.says();
            expect(moved != first) << moved;
            fs::create_directories(tree.dir / "fresh");
            expect(e2e::succeeded(tree.ftlc({"main.cpp.o", "-o", "fresh/app", "--cache=off"})));
            expect(eq(tree.says("fresh/app"), moved));
        };
}};

E2E units{"positions count unit by unit", [] {
    Tree tree("units");
    write(tree.dir / "line.cpp", "// about\nint line() { return __LINE__; }\n");
    const std::string main = "#include <cstdio>\n// about\nint line();\nint main() { std::printf(\"%d\\n\", line()); }\n";
    write(tree.dir / "main.cpp", main);
    tree.compile("line.cpp");
    tree.compile("main.cpp");
    expect(!tree.link({"main.cpp.o", "line.cpp.o"}));

    write(tree.dir / "main.cpp", replaced(main, "// about", "// about\n// more"));
    tree.compile("main.cpp");
    expect(tree.link({"main.cpp.o", "line.cpp.o"})) << "only the other unit reads its lines";

    write(tree.dir / "line.cpp", "// about\n// more\nint line() { return __LINE__; }\n");
    tree.compile("line.cpp");
    expect(!tree.link({"main.cpp.o", "line.cpp.o"}));
    expect(eq(tree.says(), std::string("3\n")));
}};

E2E warned{"a comment that a warning reads is not one to ignore", [] {
    Tree tree("warned");
    const std::string source =
        "int pick(int v) {\n    int r = 0;\n    switch (v) {\n        case 0: r = 1;  // fall through\n"
        "        case 1: return r + 1;\n        default: return 3;\n    }\n}\nint main() { return pick(2) - 3; }\n";
    write(tree.dir / "main.cpp", source);
    const std::vector<std::string> flags{"-fdefer-check", "-Werror=implicit-fallthrough"};
    tree.compile("main.cpp", flags);
    expect(!tree.link({"main.cpp.o"}));

    write(tree.dir / "main.cpp", replaced(source, "  // fall through", ""));
    tree.compile("main.cpp", flags);
    const auto r = tree.ftlc({"main.cpp.o", "-o", "app"});
    expect(r.status != 0 && r.err.contains("falls through")) << r.err;
}};

E2E off{"the switches that keep nothing", [] {
    for (const auto& [name, value] : {std::pair{"FTLC_CACHE", "0"}, std::pair{"FTLC_NOCACHE", "1"}})
        test{std::string(name)} = [name, value] {
            Tree tree("off");
            std::erase_if(tree.environment, [&](const auto& e) { return e.first == name; });
            tree.environment.emplace_back(name, value);
            write(tree.dir / "main.cpp", "int main() {}\n");
            tree.compile("main.cpp");
            expect(!tree.link({"main.cpp.o"}));
            expect(!tree.link({"main.cpp.o"}));
            expect(!fs::exists(tree.dir / "cache" / "r"));
        };
    "--cache=off"_test = [] {
        Tree tree("option");
        write(tree.dir / "main.cpp", "int main() {}\n");
        tree.compile("main.cpp");
        for (int n = 0; n < 2; ++n) expect(e2e::succeeded(tree.ftlc({"main.cpp.o", "-o", "app", "--cache=off"})));
        expect(!fs::exists(tree.dir / "cache" / "r"));
    };
}};

}
