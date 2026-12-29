# Migrating FTLC to mcpp + C++ Modules: design

**Date:** 2026-12-27 · **Status:** in progress · **Baseline:** `9100b97` (FTLC 0.4.25)
**Companions:** [implementation plan](2026-12-27-mcpp-modules-implementation-plan.md) · [spike patch for module support in FTLC](2026-12-27-ftlc-module-spike.patch)

## 0. Key points

1. **Three stages:** (1) FTLC supports named modules; (2) FTLC's sources move to C++ Modules + mcpp; (3) mcpp + FTLC + C++ Modules self-host.
2. **FTLC is a custom mcpp toolchain** (`[toolchain] default = { path = ... }`). Measured to work; only a few driver options are missing.
3. **The same sources are also built natively by GCC / LLVM through mcpp**, for conformance checking, IDE support and bootstrapping from nothing.
4. **All headers become modules.** The one exception is the registration macro header of the public plugin API.
5. **Macros become `constexpr` / `consteval` where possible.** X-macros that generate enumerators or struct members stay within a single module unit.
6. **Acceptance is differential:** with the same backend, the old and new compilers must produce byte-identical output for the same inputs.

## 1. Requirements and targets

| ID | Requirement |
|---|---|
| R1 | Build with mcpp (`build.mcpp` allowed), GCC 16.1 or LLVM 23 |
| R2 | Project headers become C++ Modules |
| R3 | Project macros become `constexpr` variables or functions where possible |
| R4 | Keep FTLC's build speed |

R4 can be read two ways, and both are hard targets here: the speed of FTLC **as a compiler**, and the time to **build FTLC itself**.

| Metric | Measured now (32 local cores) | Target |
|---|---|---|
| FTLC compiling itself | 2.6–2.7 s | ≤ baseline × 1.10 (full build with the FTLC toolchain) |
| Release build compiling user programs | median 14 ms for a small `iostream`+`map` program | ≤ baseline × 1.05 |
| GCC / LLVM full build (unity, through mcpp) | GCC `-O2` 4 min 59 s; LLVM 2 min 27 s | no slower than now |
| GCC / LLVM change to one implementation unit | same as a full build | recompile that unit and relink |

The actual times with modules under the two toolchains are **not measured yet**; the pilot task gives the first numbers. GCC / LLVM cannot reach FTLC's few-second builds, so the second-level targets apply to FTLC only.

**Non-goals:** changing the optimizer; making `src/rt` modular (it is the standard library of user programs, embedded as data, and its macros belong to the language standard); BMI interoperability with GCC / Clang.

## 2. Current state (measured)

| Item | Fact |
|---|---|
| Build | One translation unit, `src/unity.cpp`; the generators `mkembed` and `mkimage` run first |
| Self-hosting | `stage2 == stage3`; `docs/build.md` reproduces the official SHA-256 |
| Modules | Only `import std;` / `import std.compat;`: found by a text scan, after which all standard library headers are included |
| Multiple files | Merged into one token stream separated by `__ftl_tu_end`; a unit's local names are undone at its end; macros are isolated per file, but **declarations from headers leak across units** |
| Self-containment | 39 of 102 `.cpp` files pass a GCC syntax check on their own |
| Internal-linkage functions called from other files | 1558: `Parser` members 1074, lambdas in them and in `FuncGen` 202, `FuncGen` members 20, other anonymous-namespace entities 127, other lambdas 119, `static` functions 16 |
| Headers with anonymous namespaces | 5: `parser_impl.h`, `ir/util.h`, `isa.h`, `isa_bits.h`, `diag_state.h` |
| `#define` (without `src/rt`) | 100 |
| `.cpp` files that `#include` each other | for example `lexer → preprocess → lexer_raw → predef → plugin` |
| Dependence on the host compiler | An `ftlc` built by GCC matches the self-hosted one; one built by LLVM matches on 101/102 training samples (`containers.cpp -O3` differs) and the second generation converges |

`Parser` and `FuncGen` live in an anonymous namespace, which causes 1296 of the 1558; the change is small. The remaining ~260 need checking and declarations one by one.

## 3. Architecture

```
              one set of module sources src/**/*.cppm, *.cpp  +  mcpp.toml
        ┌────────────────────────┴────────────────────────┐
  FTLC as a custom mcpp toolchain                 GCC 16.1 / LLVM 23
  -c parses and checks, the link compiles         native module builds
  the whole program                               conformance / clangd / bootstrap
  release binaries and self-hosting (stage 3)
        └────────────────────────┬────────────────────────┘
          differential check: same backend, old and new output byte-identical
```

### 3.1 FTLC as an mcpp toolchain

Toolchain directory:

```
<tree>/bin/g++, gcc                     → ftlc (takes the GCC driver identity from the program name)
<tree>/include/c++/16.2.0/bits/std.cc   contains `export module std;`
```

Use: `[toolchain] default = { path = "<tree>" }` or the environment variable `MCPP_TOOLCHAIN=path:<tree>`.

Implemented and measured: a module project builds through mcpp in 0.5 s, about 0.25 s incrementally; FTLC itself (unity) builds through mcpp with FTLC in about 5 s, its output matches the baseline 103/103 and it compiles itself in 0.99× the time. What is missing is all in the driver:

| What mcpp runs | FTLC today | Change |
|---|---|---|
| The first line of `--version` must contain `g++` / `gcc` | `ftlc 0.4.25` | Answer differently when invoked as `g++` |
| `-dumpmachine` | says `x86_64-linux-gnu`, so mcpp then asks for kernel headers and glibc | say `x86_64-linux-musl` when invoked as `g++` |
| `-print-sysroot`, `-isysroot`, `-dumpdir`, `-dumpbase`, `-gsplit-dwarf` | rejected | accept |
| `-B`, `-static-libstdc++`, `-Wl,-rpath` and the like at link time | rejected | accept and ignore |
| `-fmodules` | rejected | enables module support |
| `-###`, `-shared` capability probes | rejected | keep rejecting; mcpp falls back |
| `-fdeps-*` scanning | writes an empty rule only | write `provides` / `requires` |
| `-idirafter` directories | shadow the built-in headers (mcpp passes glibc headers this way) | search after the built-in headers, as GCC does |

The identity depends on the program name alone; invoked as `ftlc`, behaviour does not change.

### 3.2 Separate compilation (implemented)

An object from FTLC's `-c` never held machine code. It is a **unit record** (source file, options, header digests, defined and undefined symbols), and the link compiles all units together as one program. Modules reuse this model:

- **A BMI is the unit record of an interface unit**, written where the mapper says or to `gcm.cache/<module>.gcm`.
- **`-c` of an importer** reads the records of the imported interfaces and parses them before the unit; it writes a record for this unit only.
- **The link** orders the units by module dependency and compiles the whole program. Each unit is code-generated once.
- **Static libraries:** records note `module:name` as a defined or undefined symbol, so member selection follows the imports.

Optimization quality and link time are those of today's whole-program compile. The cost is only in `-c`: every unit reparses its import closure.

### 3.3 GCC / LLVM backends

`build.mcpp` does four things:

1. Generates the embedded data with the host tools `mkembed` and `mkimage` (`mcpp::dep_bin`).
2. Generates the configuration module `ftlc.config` (§6).
3. Selects sources by target architecture and system.
4. Sets the link form (`x86_64-linux-musl`, static).

The `release` profile sets `lto = true` to recover the cross-unit inlining lost by splitting units. Whether the packaged GCC ships the LTO plugin needs checking.

`mkimage` depends on `ftlc.base` and `ftlc.lex`, so the host tool package must be able to use these two modules on their own. The `main` of an mcpp package can name a relative path outside the package directory (verified for a single file; globs not yet verified).

### 3.4 Bootstrap chain

```
GCC/LLVM ──mcpp──> ftlc ──mcpp + ftlc toolchain──> stage2 ──again──> stage3     requires stage2 == stage3
```

No prebuilt binary is needed. Verified today: a compiler built by GCC builds FTLC to the same bytes as the self-hosted `stage2`. For daily work a pinned release binary can serve as the seed.

## 4. Module layout

| Module | Contents | Size (lines) | Depends on |
|---|---|---|---|
| `ftlc.config` | generated: target, switches, digests | generated | none |
| `ftlc.base` | `support/*`, `targets.h`, `version.h` | 5.6k | config |
| `ftlc.x64enc` | `arch/x64/x64_asm.h` | 0.6k | base |
| `ftlc.lex` | lexing, preprocessing, predefines, libimage, plugin registry and API, `hooks.h`, `intarith.h` | 12.6k | base |
| `ftlc.ir` | `ir/*` (without lower), `isa_bits.h`, `facts` | 39.7k | base, lex |
| `ftlc.front` | parser, sema, diagnostics, lint, plugin bridge, `att_asm`, `include_report` | 91.9k | base, lex, x64enc, ir |
| `ftlc.lower` | `ir/lower`, `host_names` | 3.4k | front, ir |
| `ftlc.codegen` | `backend/`, `arch/`, `os/` | 20.2k | ir, front, x64enc |
| `ftlc.driver` | `driver/*`, `main`, generated embedded data | 5.9k | all |

```
base ─┬─> x64enc ───────────────┐
      └─> lex ──> ir ──> front ─┼─> lower ───┐
                                └─> codegen ─┴─> driver
```

Modules follow the layers rather than one module per file: the methods of the single class `Parser` are spread over more than 20 `.cpp` files, so it has to be "one internal partition declares the class, several implementation units define the methods".

**Reverse dependencies to remove first** (from the call and include graphs; type and variable dependencies are not covered, the compiler decides):

| Reverse dependency | Treatment |
|---|---|
| lex → front: `hook_name`, `int_op`, `preprocess.cpp` includes `ast.h` | move `hooks.h`, `intarith.h` into lex; check what `ast.h` is used for |
| front → codegen: `att_asm.cpp` uses `x64_asm.h` | make it a module of its own, `ftlc.x64enc` |
| ir → codegen: `driver/facts.cpp` calls `code_facts` | split facts; the machine-code part goes to codegen |
| ir → codegen: `ir/pipeline.cpp` includes `arch/wasm/structure.h` | replace with an interface that codegen injects |

## 5. Source conventions

### 5.1 Three kinds of unit

```cpp
// (1) primary interface front/front.cppm
export module ftlc.front;
export import :ast;
export import :lexer_setup;

// (2) partition (a former header) front/ast.cppm; an internal partition says module ftlc.front:parser_impl;
module;
#include <cerrno>                 // only headers needed for macros go into the global module fragment
export module ftlc.front:ast;
import std;
import ftlc.base;
export namespace Ftl { struct Type; /* … */ }

// (3) implementation unit (the former .cpp, same file name) front/sema_deduce.cpp
module ftlc.front;
import :parser_impl;
import std;
namespace Ftl { /* … */ }
```

A single-file leaf module is written the mcpp way, as one `.cppm` with `module :private;`.

### 5.2 Measured constraints

| Construct | GCC 16.1 | LLVM 23.1.6 | Rule |
|---|---|---|---|
| A `module` declaration inside `#if` | accepted | **rejected** | module declarations are unconditional |
| `module :private;` (through mcpp) | works (mcpp splits it into its own unit) | works | only for single-unit modules |
| Same, with `#include`/`#define` in the interface part | **fails** (`module already declared`) | works | no preprocessor directives before the private fragment |
| Exported inline function referring to an anonymous-namespace entity | error | warning | interfaces and templates use no TU-local entities |
| Forward declaration in one module, definition in another | error | error | forward declarations stay within a module |
| `export extern "C++"` | works | works | used during the transition; the entities stay in the global module |

In addition, the language forbids a private fragment in a module with partitions or implementation units.

### 5.3 Other

- Keep directories and main file names (`front/ast.h` → `front/ast.cppm`) so git sees renames.
- `import std;` by default. Measured: it takes FTLC the same time as including on demand (101 units: 0.39 s and 0.39 s).
- Macros such as `errno`, `INT_MAX` and `assert` still need an `#include` in the global module fragment. FTLC's `import std;` leaks macros, so only GCC/LLVM notice a missing one.
- The generators write `module ftlc.driver;` at the top of `runtime_embed.cpp` and `libimage_embed.cpp`.

## 6. Macros

| Kind | Count | Replacement |
|---|---|---|
| Function-like expressions (mostly opcode bit sets such as `FTL_COMM(b)`) | 44 | `consteval` function + `inline constexpr` variable |
| Constants | 4 | `inline constexpr` |
| Target and configuration switches (`FTL_ARCH_*`, `FTL_OS_*`, `FTL_CHECKED` …) | 7 definitions, about 135 conditional uses | `ftlc.config` + `if constexpr`; branches that cannot compile on every target become per-target source files |
| X-macros and helpers (keywords, symbols, hooks, IR opcodes, warnings, state fields) | about 40 | plain data tables become `constexpr` arrays; those generating enumerators stay within one unit; those generating struct members (`FTL_SAVED_STATE` …) become structs |
| Plugin registration (`FTLC_PLUGIN` and token pasting, relies on `__COUNTER__`) | 4 | kept, as the only macro header |

```cpp
// generated ftlc.config
export module ftlc.config;
export namespace Ftl::config {
    enum class Arch { X64, A64, Wasm32, Wasm64 };
    inline constexpr Arch arch    = Arch::X64;
    inline constexpr bool checked = false;
    inline constexpr bool plugins = false;
}
```

`FTL_CHECKED` accounts for 51 of the conditional uses, and `codegen_check.h` is included inside the body of `class FuncGen`, so it has to become a base class or a member. Check first that the checked build compiles today (not tried this time).

## 7. Module support in FTLC (stage 1)

### 7.1 State

Implemented (see the PR): module syntax, ordering by imports, BMI and mapper, P1689 scanning, toolchain identity. Tests are in `tests/cppiso/` (one directory per clause of the standard): the same cases are built by FTLC (one command with the units reversed, and `-c` one by one), by GCC directly, and by mcpp with FTLC / GCC / LLVM; 38/38 pass. The prototype also showed that 101 module units compile in the same time as a single file, within measurement.

Declarations of an interface unit stay for later units after the unit ends, so the visibility of an "import" needs no separate handling.

### 7.2 Two ways to compile

| Way | Command | Order and visibility |
|---|---|---|
| Whole program | `ftlc -fmodules a.cppm b.cpp -o x` | the driver scans the module declarations and sorts topologically; `import` decides visibility |
| Separate | `g++ -fmodules -c` (what mcpp runs) | only the import closure is loaded, through BMIs / the mapper |

### 7.3 Switch

`-fmodules` enables module support (GCC's name; `-fmodules-ts` is the same). Without it, behaviour is what it is today.

### 7.4 Semantic scope

A **lenient subset** first: accept valid module programs, without enforcing `export` visibility or module linkage. Limits:

- An importer may still see names that are not exported; same-named non-exported entities of two modules clash.
- Module names are not part of symbol mangling, so FTLC objects cannot be mixed with GCC / Clang ones across a module boundary.
- Module-level dynamic initialization runs in link order (mcpp passes the link order topologically).

GCC / LLVM in CI catch violations; full semantics is a separate task.

## 8. Verification

| Gate | Content |
|---|---|
| G1 differential | candidate and reference built by the **same backend** compile the corpus (102 sets in `src/tools/train`, the plugin examples, the frozen 0.4.25 sources) to byte-identical output |
| G2 fixed point | `stage2 == stage3` |
| G3 conformance | the module build passes with GCC 16.1 and LLVM 23 |
| G4 speed | the metrics of §1, compared with a reference on the same machine |

The reference is the unity build of `9100b97`. `checksums.txt` can no longer serve as acceptance: any change under `src/` changes the digest of the embedded sources (measured: the digest does not affect compile output).

## 9. Risks

| Risk | Response |
|---|---|
| FTLC's module support has more problems on real code | after F, pilot on `ftlc.base` before converting the rest |
| GCC 16.1 module bugs | run GCC and LLVM in the pilot; merge partitions if necessary |
| Removing anonymous namespaces and splitting units slows the compiler | G4; LTO for the GCC / LLVM backends, measure for FTLC |
| Any change to the `parser_impl` partition rebuilds all of front | accept; split `Parser` later if needed |
| Divergence from upstream | upstream released 4 versions in 25 hours, each touching 41–58 files; after headers are renamed, merges will conflict |
| The fork's `release.yml` publishes on a push to `master`: a documentation change releases as usual, a change under `src/` fails the checksum. The fork has no registered workflows today; it takes effect once Actions is enabled | M0-1 changes it first |
| Name | `readme.md` says FTLC is a trademark of Rysana and asks modified versions to use another name; settle this before distributing |

## 10. Default decisions (open to change at review)

| ID | Question | Proposal |
|---|---|---|
| D-A | Relation to upstream: hard fork, or keep tracking | hard fork (R2 and tracking hardly combine); the cleanups of M1 can be offered upstream |
| D-B | Which backend produces release binaries | FTLC, keeping self-hosting and reproducibility |
| D-C | Where the seed comes from | by default GCC / LLVM bootstrap from source; a pinned binary as an optional shortcut |
| D-D | Is FTLC module support on by default | behind `-fmodules` |
| D-E | Which macros stay | the plugin registration header and the X-macros that generate enumerators |
| D-F | Does R4 require both speed metrics | both; if only compiler speed matters, F can move later |
