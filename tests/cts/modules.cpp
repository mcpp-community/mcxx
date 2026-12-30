// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

// The C++ module tests, arranged by the clause of the standard each one checks. A case is a directory
// cppiso/module/<clause>/<name>/ with:
//   rule        the rule it states
//   units       its translation units, in dependency order; other files are headers
//   expected    the output of the program, which must exit with 0; or
//   error       the program must be rejected: the file the diagnostic must be in, and on a second line the message
// FTLC builds each case in one command with the units reversed (unless `one-command` alone applies, the file says
// why), unit by unit with -c and a link, and so with -fdefer-check, which must give the same program.
//
// FTLC_TEST_GXX and FTLC_TEST_CLANG name a GCC and a Clang that check the expectations themselves (skip-gxx and
// skip-clang say why a case is not built with one). FTLC_TEST_MCPP names an MCPP_TOOLCHAIN for FTLC, such as
// path:DIR (tools/toolchain.py): the programs that run are also built as mcpp projects with it.
//
// cppiso/known-failures lists the cases FTLC does not pass yet. A case missing from it must pass, and a case in it
// must fail, so that the list only shrinks.
import std;
import mcpplibs.mtest;
import mcpplibs.mtest.cts;
import mcpplibs.mtest.e2e;

using namespace mcpplibs::mtest;
using namespace std::chrono_literals;
namespace fs = std::filesystem;

namespace {

const fs::path data = fs::path(std::source_location::current().file_name()).parent_path() / "cppiso";

std::string read(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

std::string trimmed(std::string_view s) {
    const auto from = s.find_first_not_of(" \t\r\n"), to = s.find_last_not_of(" \t\r\n");
    return from == s.npos ? std::string() : std::string(s.substr(from, to - from + 1));
}

std::vector<fs::path> entries(const fs::path& dir) {
    std::vector<fs::path> all(fs::directory_iterator(dir), fs::directory_iterator{});
    std::ranges::sort(all);
    return all;
}

struct Case {
    fs::path dir;
    std::string name;  // <clause>/<name>
    std::vector<std::string> units;
    std::optional<std::string> expected;
    std::string error_file, message;

    explicit Case(const fs::path& path)
        : dir(path), name(path.parent_path().filename().string() + "/" + path.filename().string()) {
        std::istringstream list(read(dir / "units"));
        for (std::string unit; list >> unit;) units.push_back(unit);
        if (fs::exists(dir / "expected")) {
            expected = read(dir / "expected");
            return;
        }
        std::istringstream error(read(dir / "error"));
        std::getline(error, error_file), std::getline(error, message);
        error_file = trimmed(error_file), message = trimmed(message);
    }

    bool skip(std::string_view compiler) const { return fs::exists(dir / ("skip-" + std::string(compiler))); }
    bool one_command_only() const { return fs::exists(dir / "one-command"); }

    void copy_sources(const fs::path& to) const {
        fs::create_directories(to);
        for (const auto& file : entries(dir)) {
            const auto n = file.filename().string();
            if (n != "rule" && n != "units" && n != "expected" && n != "error" && n != "one-command"
                && !n.starts_with("skip-"))
                fs::copy(file, to / n);
        }
    }

    bool imports(const std::string& module) const {
        const std::regex line("^(export )?import " + module + ";", std::regex::ECMAScript | std::regex::multiline);
        return std::ranges::any_of(units,
                                   [&](const auto& unit) { return std::regex_search(read(dir / unit), line); });
    }

    // The module a unit declares, and whether it exports it; no name when it declares none.
    std::pair<std::string, bool> declares(std::string_view unit) const {
        const std::regex line(R"(^(export )?module ([\w.:]+);)", std::regex::ECMAScript | std::regex::multiline);
        const auto text = read(dir / unit);
        std::smatch found;
        if (!std::regex_search(text, found, line)) return {};
        return {found[2].str(), found[1].matched};
    }
};

using Steps = std::vector<std::vector<std::string>>;

Steps one_command(const std::string& ftlc, const Case& c) {
    std::vector<std::string> step{ftlc, "-fmodules", "-std=c++23"};
    step.append_range(c.units | std::views::reverse);
    step.append_range(std::array{"-o", "a.out"});
    return {step};
}

Steps separate(const std::string& ftlc, const Case& c, bool defer = false) {
    Steps steps;
    std::vector<std::string> objects;
    for (const auto& unit : c.units) {
        std::vector<std::string> step{ftlc};
        if (defer) step.push_back("-fdefer-check");
        step.push_back("-fmodules");
        if (!unit.ends_with(".c")) step.append_range(std::array{"-std=c++23", "-x", "c++"});
        step.append_range(std::array<std::string, 4>{"-c", unit, "-o", unit + ".o"});
        steps.push_back(step);
        objects.push_back(unit + ".o");
    }
    std::vector<std::string> link{ftlc};
    link.append_range(objects | std::views::reverse);
    link.append_range(std::array{"-o", "a.out"});
    steps.push_back(link);
    return steps;
}

// The C compiler beside a C++ one: g++ -> gcc, clang++ -> clang.
std::string c_compiler(std::string cxx, std::string_view from, std::string_view to) {
    if (const auto at = cxx.rfind(from); at != cxx.npos) cxx.replace(at, from.size(), to);
    return cxx;
}

Steps gxx(const std::string& compiler, const Case& c) {
    Steps steps;
    std::vector<std::string> objects;
    if (c.imports(R"(std(\.compat)?)")) {
        steps.push_back({compiler, "-std=c++23", "-fmodules", "-fsearch-include-path", "-c", "bits/std.cc"});
        if (c.imports(R"(std\.compat)"))
            steps.push_back({compiler, "-std=c++23", "-fmodules", "-fsearch-include-path", "-c", "bits/std.compat.cc"});
        objects.push_back("std.o");
    }
    for (const auto& unit : c.units) {
        if (unit.ends_with(".c"))
            steps.push_back({c_compiler(compiler, "g++", "gcc"), "-c", unit, "-o", unit + ".o"});
        else steps.push_back({compiler, "-std=c++23", "-fmodules", "-x", "c++", "-c", unit, "-o", unit + ".o"});
        objects.push_back(unit + ".o");
    }
    std::vector<std::string> link{compiler};
    link.append_range(objects);
    link.append_range(std::array{"-static", "-o", "a.out"});
    steps.push_back(link);
    return steps;
}

Steps clang(const std::string& compiler, const Case& c) {
    const std::vector<std::string> flags{compiler, "-std=c++23", "-fprebuilt-module-path=."};
    Steps steps;
    std::vector<std::string> objects;
    auto with = [&](std::initializer_list<std::string> more) {
        auto step = flags;
        step.append_range(more);
        steps.push_back(step);
    };
    for (const auto& unit : c.units) {
        objects.push_back(unit + ".o");
        if (unit.ends_with(".c")) {
            steps.push_back({c_compiler(compiler, "clang++", "clang"), "-c", unit, "-o", unit + ".o"});
            continue;
        }
        if (auto [name, exported] = c.declares(unit); !name.empty() && (exported || name.contains(':'))) {
            auto pcm = name;
            std::ranges::replace(pcm, ':', '-');
            pcm += ".pcm";
            with({"-x", "c++-module", "--precompile", unit, "-o", pcm});
            with({"-c", pcm, "-o", unit + ".o"});
        } else with({"-c", unit, "-o", unit + ".o"});
    }
    std::vector<std::string> link{compiler};
    link.append_range(objects);
    link.append_range(std::array{"-o", "a.out"});
    steps.push_back(link);
    return steps;
}

e2e::outcome run(const std::vector<std::string>& argv, const fs::path& cwd) {
    return e2e::run({.argv = argv, .cwd = cwd, .env = {{"FTLC_NOCACHE", "1"}}, .timeout = 300s});
}

std::string command(const std::vector<std::string>& step) {
    return step | std::views::drop(1) | std::views::join_with(' ') | std::ranges::to<std::string>();
}

// Whether a line of `diagnostics` reports an error in `file`.
bool error_in(std::string_view diagnostics, std::string_view file) {
    if (file.empty()) return true;
    for (const auto part : diagnostics | std::views::split('\n')) {
        const std::string_view line(part);
        if (!line.contains(": error")) continue;
        for (auto at = line.find(file); at != line.npos; at = line.find(file, at + 1)) {
            const auto end = at + file.size();
            if ((!at || line[at - 1] == '/') && end < line.size() && (line[end] == ':' || line[end] == '(')) return true;
        }
    }
    return false;
}

std::string program_output(const Case& c, const fs::path& program, const fs::path& cwd) {
    const auto r = run({program.string()}, cwd);
    if (r.status == 0 && r.out == *c.expected) return {};
    return std::format("exit {}: {}{}", r.status, r.out, r.err);
}

// Builds the case with `steps` in the new directory `work`: empty if it behaves as expected, else what happened. A
// program built a second time with the steps `again` must come out the same.
std::string judge(const Case& c, const fs::path& work, const Steps& steps, const Steps& again = {}) {
    c.copy_sources(work);
    for (const auto& step : steps) {
        const auto r = run(step, work);
        if (r) continue;
        if (c.expected || r.timed_out) return command(step) + "\n" + r.err;
        if (error_in(r.err, c.error_file) && r.err.contains(c.message)) return {};
        return "rejected, but not as expected:\n" + r.err;
    }
    if (!c.expected) return "accepted, but must be rejected";
    if (!again.empty()) {
        const auto first = read(work / "a.out");
        for (const auto& step : again)
            if (const auto r = run(step, work); !r) return "without -fdefer-check:\n" + r.err;
        if (read(work / "a.out") != first) return "the program differs from the one built without -fdefer-check";
    }
    return program_output(c, work / "a.out", work);
}

std::string judge_mcpp(const Case& c, const fs::path& work, const std::string& toolchain) {
    c.copy_sources(work / "src");
    std::ofstream(work / "mcpp.toml")
        << "[package]\nname = \"a\"\nversion = \"0.1.0\"\n\n[language]\nstandard = \"c++23\"\n";
    const auto built = e2e::run({.argv = {"mcpp", "build"},
                                 .cwd = work,
                                 .env = {{"FTLC_NOCACHE", "1"}, {"MCPP_TOOLCHAIN", toolchain}},
                                 .timeout = 900s});
    if (!built) return built.out + built.err;
    for (const auto& file : fs::recursive_directory_iterator(work / "target"))
        if (file.path().filename() == "a" && file.path().parent_path().filename() == "bin")
            return program_output(c, file.path(), work);
    return "mcpp build made no program";
}

void holds(std::string_view way, const std::string& what) {
    expect(what.empty()) << [&] { return std::format("{}: {}", way, what.substr(0, 3000)); };
}

std::map<std::string, std::string> known_failures() {
    std::map<std::string, std::string> known;
    std::istringstream list(read(data / "known-failures"));
    for (std::string line; std::getline(list, line);) {
        const auto at = line.find('#');
        const auto name = trimmed(std::string_view(line).substr(0, at));
        if (!name.empty()) known[name] = at == line.npos ? "" : trimmed(std::string_view(line).substr(at + 1));
    }
    return known;
}

// One case of the standard: FTLC, and the compilers that check the expectation.
void check(const Case& c) {
    static const auto known = known_failures();
    auto ftlc = [c] {
        const auto compiler = e2e::program("mcxx");
        const auto work = temp_dir();
        holds("one command", judge(c, work / "one", one_command(compiler, c)));
        if (!c.one_command_only()) {
            holds("-c", judge(c, work / "separate", separate(compiler, c)));
            holds("-c deferred",
                  judge(c, work / "deferred", separate(compiler, c, true), separate(compiler, c)));
        }
        if (const char* toolchain = std::getenv("FTLC_TEST_MCPP"); toolchain && c.expected)
            holds("mcpp", judge_mcpp(c, work / "mcpp", toolchain));
    };
    if (const auto it = known.find(c.name); it != known.end()) test{"mcxx"}[expect_failure{it->second}] = ftlc;
    else test{"mcxx"} = ftlc;
    if (c.one_command_only()) return;
    if (const char* compiler = std::getenv("FTLC_TEST_GXX"); compiler && !c.skip("gxx"))
        test{"g++"} = [c, compiler] { holds("g++", judge(c, temp_dir() / "gxx", gxx(compiler, c))); };
    if (const char* compiler = std::getenv("FTLC_TEST_CLANG"); compiler && !c.skip("clang"))
        test{"clang++"} = [c, compiler] { holds("clang++", judge(c, temp_dir() / "clang", clang(compiler, c))); };
}

const std::array<std::string_view, 11> clauses{
    "basic.def.odr", "basic.link", "basic.lookup", "module.context", "module.glob.frag", "module.import",
    "module.interface", "module.private.frag", "module.reach", "module.unit", "std.modules"};

void clause_cases(std::string_view section) {
    for (const auto& dir : entries(data / "module" / section)) {
        const Case c(dir);
        test{dir.filename().string()}[clause{std::string(section)}] = [c] { check(c); };
    }
}

CTS basic_def_odr{"basic.def.odr", [] { clause_cases("basic.def.odr"); }};
CTS basic_link{"basic.link", [] { clause_cases("basic.link"); }};
CTS basic_lookup{"basic.lookup", [] { clause_cases("basic.lookup"); }};
CTS module_context{"module.context", [] { clause_cases("module.context"); }};
CTS module_global{"module.glob.frag", [] { clause_cases("module.glob.frag"); }};
CTS module_import{"module.import", [] { clause_cases("module.import"); }};
CTS module_interface{"module.interface", [] { clause_cases("module.interface"); }};
CTS module_private{"module.private.frag", [] { clause_cases("module.private.frag"); }};
CTS module_reach{"module.reach", [] { clause_cases("module.reach"); }};
CTS module_unit{"module.unit", [] { clause_cases("module.unit"); }};
CTS std_modules{"std.modules", [] { clause_cases("std.modules"); }};

CTS listed{"every clause and known failure names a case", [] {
    for (const auto& dir : entries(data / "module"))
        expect(std::ranges::contains(clauses, dir.filename().string()))
            << [&] { return "no case runs the clause " + dir.filename().string(); };
    for (const auto& [name, why] : known_failures())
        expect(fs::exists(data / "module" / name / "units"))
            << [&] { return "known-failures names no case: " + name; };
}};

}
