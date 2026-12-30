// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

// Run-time tests of the bundled library's containers and owning pointers: each containers/NAME.cpp checks itself and must
// print containers/NAME.out, without and with optimization. Clang and GCC print the same with their libraries.
import std;
import mcpplibs.mtest;
import mcpplibs.mtest.e2e;

using namespace mcpplibs::mtest;
using namespace std::chrono_literals;
namespace fs = std::filesystem;

namespace {

E2E containers{"the bundled containers behave as their model", [] {
    const auto data = fs::path(std::source_location::current().file_name()).parent_path() / "containers";
    std::vector<fs::path> sources;
    for (const auto& file : fs::directory_iterator(data))
        if (file.path().extension() == ".cpp") sources.push_back(file.path());
    std::ranges::sort(sources);
    for (const auto& source : sources)
        for (const std::string level : {"-O0", "-O2"})
            test{source.filename().string() + " " + level} = [source, level] {
                const auto dir = temp_dir();
                const auto built = e2e::run({.argv = {e2e::program("mcxx"), "-std=c++23", level, source.string(), "-o",
                                                      "a.out"},
                                             .cwd = dir,
                                             .env = {{"FTLC_NOCACHE", "1"}},
                                             .timeout = 300s});
                expect(fatal(e2e::succeeded(built))) << built.err;
                const auto r = e2e::run({.argv = {(dir / "a.out").string()}, .cwd = dir, .timeout = 300s});
                expect(e2e::golden(fs::path(source).replace_extension(".out"), r.out));
            };
}};

}
