// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

// Run-time tests of the bundled C library on the native target: each libc/NAME.c is built and run in an empty
// directory and must print libc/NAME.out, which glibc prints too.
import std;
import mcpplibs.mtest;
import mcpplibs.mtest.e2e;

using namespace mcpplibs::mtest;
using namespace std::chrono_literals;
namespace fs = std::filesystem;

namespace {

E2E libc{"the bundled C library prints what glibc prints", [] {
    const auto data = fs::path(std::source_location::current().file_name()).parent_path() / "libc";
    std::vector<fs::path> sources;
    for (const auto& file : fs::directory_iterator(data))
        if (file.path().extension() == ".c") sources.push_back(file.path());
    std::ranges::sort(sources);
    for (const auto& source : sources)
        test{source.filename().string()} = [source] {
            const auto dir = temp_dir();
            const auto built = e2e::run({.argv = {e2e::program("mcxx"), source.string(), "-o", "a.out"},
                                         .cwd = dir,
                                         .env = {{"FTLC_NOCACHE", "1"}},
                                         .timeout = 120s});
            expect(fatal(e2e::succeeded(built))) << built.err;
            const auto r = e2e::run({.argv = {(dir / "a.out").string()}, .cwd = dir});
            expect(e2e::golden(fs::path(source).replace_extension(".out"), r.out));
        };
}};

}
