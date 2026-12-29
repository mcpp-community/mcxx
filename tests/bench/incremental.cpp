// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

// What a rebuild after one change pays, with definitions in the module interface and in implementation units. The
// build is the one a build system makes: a changed file is compiled, the importers of an interface only if its
// compiled interface changed, and the program is linked. Set FTLC_BENCH=1 to measure, on a machine nothing else uses.
import std;
import mcpplibs.mtest;
import mcpplibs.mtest.bench;
import mcpplibs.mtest.e2e;

using namespace mcpplibs::mtest;
using namespace std::chrono_literals;
namespace fs = std::filesystem;

namespace {

constexpr int users = 32;

void write(const fs::path& path, std::string_view text) { std::ofstream(path, std::ios::binary) << text; }

std::string read(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

// The module every unit imports: its declarations and definitions, together or apart.
struct Core {
    std::string note = "// core\n";
    std::string parameters = "int v";
    std::string body = "    int sum = 0;\n    for (int i = 0; i < v; ++i) sum += i;\n    return sum;\n";
    std::string member = "return value + 1;";

    std::string interface(bool split) const {
        const std::string head = note + "export module core;\nimport std;\n";
        const std::string body_of_sum = split ? ";\n" : " {\n" + body + "}\n";
        const std::string body_of_next = split ? ";" : " { " + member + " }";
        return head + "export int sum(" + parameters + ")" + body_of_sum
               + "export struct Counter {\n    int value = 0;\n    int next() const" + body_of_next + "\n};\n";
    }

    std::string implementation() const {
        return note + "module core;\nint sum(" + parameters + ") {\n" + body + "}\nint Counter::next() const { "
               + member + " }\n";
    }
};

// A project in one layout, built the way a build system would.
struct Project {
    fs::path dir;
    bool split;

    Project(bool apart) : dir(temp_dir() / (apart ? "split" : "interface")), split(apart) {
        fs::create_directories(dir);
        std::string main = "import core;\n";
        for (int k = 0; k < users; ++k) {
            write(dir / std::format("u{}.cpp", k),
                  std::format("import std;\nimport core;\nint u{}() {{\n    std::vector<int> v{{sum({}), "
                              "Counter{{}}.next()}};\n    std::ranges::sort(v);\n    return v.front();\n}}\n",
                              k, k));
            main += std::format("int u{}();\n", k);
        }
        main += "int main() {\n    int n = 0;\n";
        for (int k = 0; k < users; ++k) main += std::format("    n += u{}();\n", k);
        write(dir / "main.cpp", main + "    return n == 0;\n}\n");
        save(Core{});
    }

    // Writes the module's files; the names of those whose text changed.
    std::vector<std::string> save(const Core& core) const {
        std::vector<std::string> changed;
        auto put = [&](const std::string& file, const std::string& text) {
            if (read(dir / file) == text) return;
            write(dir / file, text);
            changed.push_back(file);
        };
        put("core.cppm", core.interface(split));
        if (split) put("core.cpp", core.implementation());
        return changed;
    }

    void ftlc(std::vector<std::string> arguments) const {
        arguments.insert(arguments.begin(), e2e::program("mcxx"));
        const auto r = e2e::run(
            {.argv = std::move(arguments), .cwd = dir, .env = {{"FTLC_NOCACHE", "1"}}, .timeout = 600s});
        expect(fatal(e2e::succeeded(r))) << r.err;
    }

    void compile(const std::string& unit) const {
        ftlc({"-std=c++23", "-fmodules", "-c", unit, "-o", unit + ".o"});
    }

    std::vector<std::string> importers() const {
        std::vector<std::string> units{"main.cpp"};
        for (int k = 0; k < users; ++k) units.push_back(std::format("u{}.cpp", k));
        if (split) units.push_back("core.cpp");
        return units;
    }

    void link() const {
        std::vector<std::string> arguments{"core.cppm.o"};
        for (const auto& unit : importers()) arguments.push_back(unit + ".o");
        arguments.append_range(std::array{"-o", "app"});
        ftlc(arguments);
    }

    // Compiles what `changed` makes stale and links; how many units it compiled.
    int rebuild(std::vector<std::string> changed) const {
        int compiled = 0;
        if (std::erase(changed, "core.cppm")) {
            const auto interface = dir / "gcm.cache" / "core.gcm";
            const std::string before = read(interface);
            compile("core.cppm");
            ++compiled;
            if (read(interface) != before) changed = importers();
        }
        for (const auto& unit : changed) compile(unit), ++compiled;
        link();
        return compiled;
    }
};

using Change = std::pair<std::string, void (*)(Core&)>;

const std::array<Change, 6> changes{{
    {"comment", [](Core& c) { c.note = "// core, noted\n"; }},
    {"one-line", [](Core& c) { c.member = "return value + 2;"; }},
    {"several-lines",
     [](Core& c) { c.body = "    int sum = 0;\n    for (int i = v; i > 0; --i)\n        sum += i - 1;\n\n    return sum;\n"; }},
    {"lines-added", [](Core& c) { c.note += "//\n//\n//\n"; }},
    {"signature", [](Core& c) { c.parameters = "int v, int from = 0"; }},
    {"nothing", [](Core&) {}},
}};

Bench incremental{"a rebuild after one change, by layout",
                  skip_if{!std::getenv("FTLC_BENCH"), "set FTLC_BENCH=1 to measure"}, timeout{20min}, [] {
    for (const bool split : {false, true}) {
        const Project project(split);
        const std::string layout = split ? "split" : "interface";
        project.compile("core.cppm");
        for (const auto& unit : project.importers()) project.compile(unit);
        project.link();
        for (const auto& [name, apply] : changes) {
            Core core;
            apply(core);
            const auto start = std::chrono::steady_clock::now();
            const int compiled = project.rebuild(project.save(core));
            const std::chrono::duration<double> took = std::chrono::steady_clock::now() - start;
            metric(layout + "." + name + ".units", compiled, "");
            metric(layout + "." + name + ".time", took.count(), "s");
            project.rebuild(project.save(Core{}));
        }
    }
}};

}
