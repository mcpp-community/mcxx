# Build from source

mcxx's sources are C++ modules. [mcpp](https://github.com/mcpp-community/mcpp) builds them for x86-64 Linux, with
LLVM or with an mcxx [toolchain directory](modules.md#with-mcpp):

```sh
MCPP_TOOLCHAIN=llvm@23.1.6 mcpp build --release
```

GCC 16.1 and 16.2 do not build these sources yet: their modules support fails on them.

## Release build

A release is built by mcxx itself, carries a cache of precompiled runtime code and is optimized with a profile of its
own compiles. `tools/perf.py` does the steps, starting from any mcxx, such as the one mcpp built with LLVM:

```sh
seed=$(find target -type f -path '*/bin/mcxx' -not -path 'target/.build/*')
python3 tools/perf.py build build/release --seed "$seed" --pgo   # build/release/mcxx
tools/toolchain.py build/release/mcxx build/toolchain            # for mcpp
```

The profile makes the front end faster, so it shows in debug builds (7 to 15% less CPU time at `-O0`) and hardly at
`-O3`. The compiler writes the same bytes with or without it. Without `--pgo` the build is quicker, and that is what
the speed gate compares with upstream. The training runs under `setarch -R`, so that two builds of one commit in the
same place give the same compiler; in another directory the profile, and so the compiler, differs slightly.

`tools/selfhost.sh` builds mcxx with mcpp and itself three times over and checks that stages 2 and 3 are the same
bytes. `tools/selfhost.sh <mcxx>` starts from that compiler instead of LLVM.

## Layout

| directory | holds |
|---|---|
| `src` | `main.cpp`, which runs `ftlc.main` |
| `ftlc` | [FTLC](https://github.com/rysana-os/ftlc) 0.5.3 in the layout of its tree, as modules, with the changes that could not be separated from it |
| `modules` | what mcxx adds: C++ modules, build speed, system interfaces and containers |
| `tests` | unit, end-to-end, conformance and benchmark programs |
| `tools` | the generators and the scripts below |

## Tests

The tests are in [mtest](https://github.com/mcpp-community/mtest)'s layout: `tests/unit` (the compiler's modules on
their own), `tests/e2e` (mcxx as it is run), `tests/cts` (C++ modules, by clause of the standard) and `tests/bench`.
mcpp builds and runs them, against the mcxx it builds or against the one `MCPP_BIN_MCXX` names:

```sh
MCPP_TOOLCHAIN=llvm@23.1.6 mcpp test
MCPP_TOOLCHAIN=llvm@23.1.6 MCPP_BIN_MCXX=$PWD/build/release/mcxx mcpp test --no-programs
```

`FTLC_TEST_CLANG` and `FTLC_TEST_GXX` also check the module tests' expectations with those compilers,
`FTLC_TEST_MCPP` builds their programs with an mcpp toolchain such as `path:$PWD/build/toolchain`, and `FTLC_BENCH=1`
runs the benchmarks. `tests/cts/cppiso/known-failures` lists the module cases that do not pass yet.

`python3 tools/verify.py compare <ref> <mcxx>` compiles the same programs with a reference build of upstream FTLC
0.5.3 and with mcxx, and compares what they write.

## Benchmark

`tests/bench/run.py` compares mcxx with other compilers: it times their builds and their programs, checks that all of
them print the same and writes `report.md`, with the raw samples beside it.

```sh
python3 tests/bench/run.py --config bench.json --out bench-report
```

The configuration names the compilers of the machine; `tests/bench/config.example.json` shows its form. Suites
(`--suites`, all by default):

- `kernels`: the programs of `tests/bench/kernels`, compile time and run time;
- `single`: one source file, release and debug, clean and after an edit;
- `project`: a generated project of `project_sizes` modules, as headers, as C++ modules built by mcpp and in Blood,
  through the edits `tests/bench/gen.py` lists;
- `real`: the projects under `real`, and each compiler of `self_build` compiling its own sources.

A sample counts if the machine was at least 90% idle just before it, and the candidate is measured twice: read a
difference only if it is larger than the one between those two columns.
