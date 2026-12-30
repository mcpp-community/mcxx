# FTLC on mcpp + C++ Modules: implementation plan

**Date:** 2026-12-27 · **Status:** the main line of all three stages is done; see the tables and "Open items" · **Design:** [design](2026-12-27-mcpp-modules-design.md) · **PR:** mcpp-community/ftlc#2

## Principles

- Commit checkpoints to the same PR; each commit builds on its own.
- Gates: **G1** identical output, **G2** `stage2 == stage3`, **G3** GCC and LLVM builds pass, **G4** no speed regression (defined in §8 and §1 of the design).
- `unity.cpp` stays usable until the module conversion, and the converting commit deletes it.
- Sizes: **S** a few files; **M** one layer or subsystem; **L** front end scale (about 90k lines) or the whole pipeline. No time estimates.

## Stages

| Stage | Goal | Exit condition |
|---|---|---|
| 1 | FTLC supports named modules (lenient subset) and works as an mcpp toolchain | mcpp with FTLC builds the module test projects with the same results as GCC and LLVM; G1 |
| 2 | FTLC's sources move to C++ Modules + mcpp | the only project header left is the plugin macro header; GCC, LLVM and FTLC all build it; G1, G3, G4 |
| 3 | mcpp + FTLC + C++ Modules self-host | mcpp with FTLC builds the modular FTLC, `stage2 == stage3`, time within target |

## Dependencies

```mermaid
graph TD
  subgraph S1[Stage 1]
    A1[S1-1 toolchain identity and options] --> A4
    A2[S1-2 module syntax] --> A3[S1-3 whole-program ordering and visibility]
    A2 --> A4[S1-4 separate compilation and BMI]
    A4 --> A5[S1-5 std module and toolchain directory]
    A3 --> A6[S1-6 tests and differential check]
    A5 --> A6
  end
  A6 --> M0[M-1 mcpp skeleton]
  M0 --> C[C structural cleanup]
  M0 --> K[K macros]
  C --> P[P pilot ftlc.base]
  P --> T[T convert layer by layer]
  K --> T
  T --> E[E wrap-up]
  E --> B1[B-1 build itself with the FTLC toolchain] --> B2[B-2 fixed point] --> B3[B-3 speed] --> B4[B-4 CI and release]
```

## Stage 1: modules in FTLC (done)

| ID | Task | State |
|---|---|---|
| S1-1 | Identity and queries when invoked as `g++`; accept the options mcpp passes | done |
| S1-2 | `-fmodules` and module syntax; interface declarations kept across units | done |
| S1-3 | Ordering by imports, diagnostics for missing modules and cycles | done; `import` does not control visibility yet (lenient subset) |
| S1-4 | P1689 scan, mapper, BMI (unit record), static libraries | done |
| S1-5 | Script for `std.cc` and the toolchain directory; FTLC's own `mcpp.toml` | done |
| S1-6 | Module tests, differential check, user documentation | done: 38/38; 103/103; 0.99× |

## Stage 2: move to C++ Modules + mcpp (main line done)

What differs from the original plan: instead of converting layer by layer, a one-off script converted everything (first make each `.cpp` a translation unit of its own and remove the reverse dependencies, then turn the whole into modules), because the intermediate form could not be accepted layer by layer.

| ID | Task | State |
|---|---|---|
| M-1 | mcpp build | done: root package, two host tools, `build.mcpp` |
| M-2 | CI runs `verify.py` and the module tests | **not done** |
| C-1..C-9 | Structural cleanup while still headers, multi-unit build | done |
| P, T | Modules `ftlc.base`, `x64enc`, `lex`, `ir`, `front`, `codegen`, `driver` (lowering is part of `front`) | done: self-contained headers became partitions, the former `.cpp` files are implementation units; see below for the headers that stay |
| K-1..K-5 | Macros | what can be rewritten is done: 30 operation-set macros became `constexpr OpSet` (same output, same compile speed); `#define`s in the compiler sources (without `src/rt`) went from 98 to 68, reasons below |
| E-1 | Delete `unity.cpp` and `extern "C++"` | partly: `unity.cpp` is gone; `extern "C++"` stays (lower layers still forward-declare entities the upper layers define) |
| E-2 | Plugins | done: `plugin/builtin.cpp` compiles the built-in plugins as an importer; plugin sources unchanged |
| E-3 | Documentation | done: every command in `docs/build.md` was run and works |

### Headers and macros that stay

| Kept | Reason |
|---|---|
| `config.h`, `version.h`, `support/diag_macros.h`, `support/sanity.h`, `lex/keywords.h`, `ir/ops.h`, `front/saved_state.h`, `plugin/macros.h` | they only define macros or macro lists, which modules do not export |
| `arch/x64/isa.h`, `codegen_check.h`, `win64.h`, `os/windows/pe.h` | fragments included inside a class body or in the middle of a file; they cannot be units |
| `plugin/plugin.h`, `load.h` | plugin source compatibility |
| `support/sha256.h`, `tools/embed.h` | shared with the build-time tools |
| X-macro lists and expansions, stringizing (`GATED`, `HookId` names) | the language has no substitute |
| Target and system conditions, CPU baseline macros, `FTLC_PLUGIN`, `FTLC_VERSION_FULL` | decided during preprocessing |
| `FTL_CHECKED` / `FTL_CK` | as functions, the checking code would have to compile in every build |

### Verification

| Item | Result |
|---|---|
| G1 differential (baseline `9100b97`) | x64: FTLC build and LLVM build (same-backend baseline) 103/103; a64-linux, a64-macos, x64-windows, wasm32, wasm64 cross compilers 102/102 each |
| G2 | `stage2 == stage3` (both the `docs/build.md` steps and `tools/selfhost.sh`) |
| G3 | LLVM 23.1.6 passes; **GCC 16.1 / 16.2 fail** |
| G4 | compiler speed 0.98–1.01×; with other load on the machine a single measurement swings to 1.10 |
| Module tests | FTLC one command and `-c`, GCC directly, mcpp (LLVM, GCC and FTLC toolchains) 44/44 |

The GCC failures are all in its module implementation: implicit special members judged deleted, BMI read failures, `operator<=>` mangling clashes, `cc1plus` segfaults. The workarounds made so far (`extern constinit thread_local`, the preprocessor as an internal partition, `<cmath>` removed from global module fragments) get 162/173 units through; no more effort was put into the rest.

### FTLC bugs fixed during the conversion

| Bug | Symptom |
|---|---|
| The multi-unit view filter applied to interface units | importers lost non-template overloads, could not find types through aliases, lost using directives at template instantiation |
| `-c` demanded the interface of an `import` in a disabled `#if` | mcpp's dependency scan follows the preprocessor, so that interface is never built first |
| `const` / `constexpr` variables without `inline` in interface units and partitions got internal linkage | importers reported undeclared identifiers |

## Stage 3: mcpp + FTLC + C++ Modules self-host (done)

| ID | Task | State |
|---|---|---|
| B-1 | mcpp builds the modular FTLC with the FTLC toolchain | done |
| B-2 | Fixed point | done: `tools/selfhost.sh` bootstraps from LLVM, `stage2 == stage3`, about 50 s |
| B-3 | Time | measured; the full build **misses the target** (below) |
| B-4 | CI and release | **partly**: `release.yml` is in module form but has not run; `checksums.txt` belongs to the upstream binary and is not updated |

| Scenario (32 cores) | Time |
|---|---|
| One command compiling all module sources / baseline unity | 2.04–2.19 s / 1.98–2.00 s |
| mcpp + FTLC full build (with generators) | 8.1 s (mcpp + unity was about 5 s) |
| mcpp + LLVM full `--release` | 20.6 s |
| mcpp + FTLC: no change / one implementation unit / one interface partition | 0.33 s / 2.5 s / 5.6 s |

## Open items

1. Remove `extern "C++"` so declarations belong to their modules.
2. FTLC full build time: at `-c`, importers reparse interface units.
3. GCC support: recheck with new GCC versions.
4. CI (M-2, B-4) and release checksums.
