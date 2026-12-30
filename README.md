# mcxx

A C23 and C++23 compiler for C++ Modules, used with [mcpp](https://github.com/mcpp-community/mcpp). It runs on
x86-64 Linux and writes static executables.

## Install

```sh
xlings install mcpp -y
curl -LO https://github.com/mcpp-community/mcxx/releases/download/0.0.1.053/mcxx-0.0.1.053-x86_64-linux.tar.gz
tar -xzf mcxx-0.0.1.053-x86_64-linux.tar.gz
export MCPP_TOOLCHAIN=path:$PWD/mcxx-0.0.1.053-x86_64-linux
```

## Hello, C++ Modules!

```sh
mcpp new hello && cd hello
```

`src/hello.cppm`:

```cpp
export module hello;
import std;

export void hello() { std::println("Hello, C++ Modules!"); }
```

`src/main.cpp`:

```cpp
import hello;

int main() { hello(); }
```

```sh
mcpp run
```

## Benchmarks

Measured on 2026-12-30 on an i9-13900K held to its P-cores (16 threads), Linux 6.8, with mcpp 2026.12.29.2, Clang
23.1.6, GCC 16.1.0, [Blood](https://github.com/anomalyco/blood) 0.0.25 and FTLC 0.5.3, the upstream release, which has
no C++ modules. Seconds of wall-clock time, the best of 3 runs taken with those threads idle; the fastest in a row is
bold. The mcxx release is built with a profile of its own compiles; FTLC's release has none.
Measuring mcxx twice in one run differed by up to 9%, so gaps of that size say nothing.
[`tests/bench/run.py`](tests/bench/run.py) takes the measurements.

### Building mcpp

mcpp 2026.12.22.1, unmodified (238 files and 160,000 lines in `src/`), with `mcpp build --release`.

|  | mcxx | Clang | GCC |
|---|---:|---:|---:|
| Clean build | **26.9** | 114.7 | 354.6 |
| Second directory, shared cache | **17.0** | 63.8 | 182.0 |
| Comment in an interface unit | **0.959** | 38.3 | 3.08 |
| New function in an implementation unit | 7.66 | **1.95** | 4.55 |

The last row is where mcxx is behind: its link compiles the whole program, so an edit costs more the larger the
program is.

### A project of 200 modules

A generated program, built by mcpp, with one edit at a time.

|  | mcxx | Clang | GCC |
|---|---:|---:|---:|
| Clean build | **1.13** | 5.00 | 15.4 |
| Second directory, shared cache | **1.14** | 5.23 | 15.4 |
| Nothing changed | **0.015** | **0.015** | **0.015** |
| Comment in a function | **0.093** | 0.303 | 0.613 |
| Function body | **0.278** | 0.360 | 0.770 |
| Inline function in an interface | **0.278** | 0.729 | 1.83 |
| Private signature | **0.279** | 0.366 | 0.757 |
| Exported signature | **0.319** | 0.728 | 1.83 |
| New import | **0.282** | 0.362 | 0.759 |
| New module | **0.321** | 0.730 | 1.82 |

The same program as headers and sources (16 compiles at once, then the link), and in Blood:

|  | mcxx | FTLC 0.5.3 | Clang | GCC | Blood |
|---|---:|---:|---:|---:|---:|
| Clean build | **0.328** | 0.483 | 8.16 | 15.3 | 7.14 |
| Comment in a function | **0.017** | 0.168 | 0.356 | 0.676 | 5.21 |
| Function body | **0.154** | 0.172 | 0.356 | 0.676 | 5.34 |
| Inline function in an interface | **0.154** | 0.168 | 0.358 | 0.677 | 5.28 |
| Private signature | **0.155** | 0.165 | 0.358 | 0.676 | 5.65 |
| Exported signature | **0.157** | 0.164 | 0.359 | 0.676 | 5.74 |
| New import | **0.160** | 0.168 | 0.360 | 0.681 | 5.76 |
| New module | 0.157 | 0.164 | **0.044** | 0.101 | 5.76 |

### Building the compiler

Each compiling its own sources in one command at `-O3`. The sources differ (mcxx has more, as modules), and mcxx's
profile was trained on exactly these.

|  | mcxx | FTLC 0.5.3 |
|---|---:|---:|
| Own sources | **2.28** | 2.41 |

### One file

[`five.cpp`](tests/bench/kernels/five.cpp), five kernels in one program; the debug build is `-O0` (Blood: `--dev`).

|  | mcxx | FTLC 0.5.3 | Clang | GCC | Blood |
|---|---:|---:|---:|---:|---:|
| Release | **0.013** | 0.014 | 0.520 | 1.36 | 0.883 |
| Release, after an edit | **0.013** | 0.014 | 0.522 | 1.37 | 0.562 |
| Debug | **0.009** | 0.011 | 0.346 | 0.577 | 0.506 |
| Debug, after an edit | **0.009** | 0.011 | 0.343 | 0.577 | 0.226 |

### Kernels

[Single-file programs](tests/bench/kernels), compiled with `-O3 -march=x86-64-v3`. Blood has the first only. Every
build of a program printed the same output.

Compile time:

|  | mcxx | FTLC 0.5.3 | Clang | GCC | Blood |
|---|---:|---:|---:|---:|---:|
| five | **0.013** | 0.014 | 0.512 | 1.38 | 0.871 |
| objects | **0.009** | 0.011 | 0.214 | 0.360 | – |
| streams | **0.010** | 0.013 | 0.751 | 2.01 | – |
| tables | **0.012** | 0.014 | 0.314 | 0.523 | – |
| templates | **0.134** | 0.169 | 1.88 | 4.04 | – |

Run time, pinned to one core:

|  | mcxx | FTLC 0.5.3 | Clang | GCC | Blood |
|---|---:|---:|---:|---:|---:|
| five nbody | 0.562 | 0.589 | **0.538** | 0.599 | 0.559 |
| five trees | **0.276** | 0.351 | 1.25 | 0.815 | 0.283 |
| five words | **0.289** | 0.381 | 0.727 | 0.695 | 0.299 |
| five sort | 0.317 | **0.298** | 0.710 | 1.65 | 0.332 |
| five sieve | **0.586** | 0.589 | 0.621 | 0.643 | 0.604 |
| tables large | **0.452** | 0.486 | 1.73 | 1.34 | – |
| tables long | **1.45** | 1.50 | 2.11 | 2.33 | – |
| objects dispatch | 0.818 | **0.816** | 0.945 | 0.965 | – |
| objects except | **0.066** | 0.067 | 1.17 | 0.528 | – |
| streams format | **0.269** | **0.269** | 0.586 | 0.635 | – |
| streams pipeline | **0.838** | 0.892 | 0.846 | 0.976 | – |

## Documentation

- [C++ modules](docs/modules.md)
- [Faster rebuilds](docs/rebuilds.md)
- [Build from source](docs/build.md)
- The language, library and diagnostics are [FTLC's](ftlc/docs/start-here.md).

mcxx is based on [FTLC](https://github.com/rysana-os/ftlc) 0.5.3, whose code under [`ftlc/`](ftlc) is MIT with a
runtime exception ([ftlc/LICENSE](ftlc/LICENSE)); what mcxx adds is Apache 2.0 ([LICENSE-APACHE](LICENSE-APACHE)).
