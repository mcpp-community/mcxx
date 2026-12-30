// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

// Run-time tests of what the optimizer vectorizes: each vectorize/NAME.cpp must print vectorize/NAME.out, without and
// with optimization. Clang prints the same.
import std;
import mcpplibs.mtest;
import mcpplibs.mtest.e2e;

using namespace mcpplibs::mtest;
using namespace std::chrono_literals;
namespace fs = std::filesystem;

namespace {

E2E vectorized{"vectorized code computes what the source says", [] {
    const auto data = fs::path(std::source_location::current().file_name()).parent_path() / "vectorize";
    std::vector<fs::path> sources;
    for (const auto& file : fs::directory_iterator(data))
        if (file.path().extension() == ".cpp") sources.push_back(file.path());
    std::ranges::sort(sources);
    for (const auto& source : sources)
        for (const std::string level : {"-O0", "-O2", "-O3"})
            test{source.filename().string() + " " + level} = [source, level] {
                const auto dir = temp_dir();
                const auto built = e2e::run({.argv = {e2e::program("mcxx"), "-std=c++23", level, "-march=x86-64-v3",
                                                      "-ffp-contract=off", source.string(), "-o", "a.out"},
                                             .cwd = dir,
                                             .env = {{"FTLC_NOCACHE", "1"}},
                                             .timeout = 300s});
                expect(fatal(e2e::succeeded(built))) << built.err;
                const auto r = e2e::run({.argv = {(dir / "a.out").string()}, .cwd = dir, .timeout = 300s});
                expect(e2e::golden(fs::path(source).replace_extension(".out"), r.out));
            };
}};

}
