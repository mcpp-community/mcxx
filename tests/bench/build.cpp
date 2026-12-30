// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

// How long a module build takes, checked at once and deferred to the link: units that import one module, which
// imports std. Set FTLC_BENCH=1 to measure, on a machine nothing else uses.
import std;
import mcpplibs.mtest;
import mcpplibs.mtest.bench;
import mcpplibs.mtest.e2e;

using namespace mcpplibs::mtest;
using namespace std::chrono_literals;
namespace fs = std::filesystem;

namespace {

constexpr int units = 32;

void write(const fs::path& path, std::string_view text) { std::ofstream(path, std::ios::binary) << text; }

void sources(const fs::path& dir) {
    write(dir / "base.cppm",
          "export module base;\nimport std;\nexport std::string name(int k) { return std::format(\"u{}\", k); }\n");
    std::string main = "import std;\n";
    for (int k = 0; k < units; ++k) {
        const auto unit = std::format("u{}", k);
        write(dir / (unit + ".cpp"),
              std::format("import std;\nimport base;\nint {}() {{\n    std::vector<std::string> v{{name({}), "
                          "name(1)}};\n    std::ranges::sort(v);\n    return int(v.front().size());\n}}\n",
                          unit, k));
        main += std::format("int {}();\n", unit);
    }
    main += "int main() {\n    int n = 0;\n";
    for (int k = 0; k < units; ++k) main += std::format("    n += u{}();\n", k);
    write(dir / "main.cpp", main + "    return n == 0;\n}\n");
}

// Runs FTLC in `dir`; the seconds it took.
double ftlc(const fs::path& dir, std::vector<std::string> arguments, const fs::path& cache) {
    arguments.insert(arguments.begin(), e2e::program("mcxx"));
    const auto start = std::chrono::steady_clock::now();
    const auto r = e2e::run({.argv = std::move(arguments),
                             .cwd = dir,
                             .env = {{"FTLC_CACHE_DIR", cache.string()}, {"FTLC_ACCEL", std::nullopt}},
                             .timeout = 600s});
    expect(fatal(e2e::succeeded(r))) << r.err;
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
}

Bench build{"a module build, checked and deferred",
            skip_if{!std::getenv("FTLC_BENCH"), "set FTLC_BENCH=1 to measure"}, timeout{10min}, [] {
    for (const bool deferred : {false, true}) {
        const std::string way = deferred ? "deferred" : "checked";
        const auto dir = temp_dir() / way, cache = dir / "cache";
        fs::create_directories(dir);
        sources(dir);
        std::vector<std::string> link;
        double compile = 0;
        auto one = [&](const std::string& unit) {
            std::vector<std::string> arguments{"-std=c++23", "-fmodules", "-c", unit, "-o", unit + ".o"};
            if (deferred) arguments.insert(arguments.begin(), "-fdefer-check");
            compile += ftlc(dir, arguments, cache);
            link.push_back(unit + ".o");
        };
        one("base.cppm");
        for (int k = 0; k < units; ++k) one(std::format("u{}.cpp", k));
        one("main.cpp");
        link.append_range(std::array{"-o", "app"});
        metric(way + ".compile", compile, "s");
        metric(way + ".link", ftlc(dir, link, cache), "s");
        // A second link after one unit changed: what a rebuild pays.
        write(dir / "u0.cpp", "import std;\nint u0() { return 1; }\n");
        std::vector<std::string> arguments{"-std=c++23", "-fmodules", "-c", "u0.cpp", "-o", "u0.cpp.o"};
        if (deferred) arguments.insert(arguments.begin(), "-fdefer-check");
        const auto again = ftlc(dir, arguments, cache);
        metric(way + ".rebuild", again + ftlc(dir, link, cache), "s");
    }
}};

}
