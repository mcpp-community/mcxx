# Full C++ Modules conformance in FTLC, building mcpp, and performance: sub-design

**Date:** 2026-12-27; 3rd revision 2026-12-28 · **Status:** reviewed, in progress · **Parent:** [design](2026-12-27-mcpp-modules-design.md), [plan of stages 1 and 2](2026-12-27-mcpp-modules-implementation-plan.md) · **Implementation plan of this design:** [2026-12-28](2026-12-28-ftlc-module-conformance-implementation-plan.md) · **PR:** mcpp-community/ftlc#2 · **Cases:** [`tests/cts/`](../../tests/cts/modules.cpp)

## 0. Conclusions

1. Scope is named modules: interface units, implementation units, partitions, global module fragment, private fragment, `import std` / `std.compat`. No header units. Today 15 of 35 rules conform (Clang 23.1.6: 35/35).
2. Architecture: isolate the symbol table per unit, import through export tables; code generation stays one whole program in one process.
3. Directories: upstream's main directories stay; code of this fork lives in a top-level `modules/` (next to `src/`): semantics in `modules/cppiso/`, acceleration in `modules/accel/`, the system interface in `modules/sys/`. One package.
4. Headers: the global module fragment keeps only two exceptions, `ftlc.sys` and `setjmp`.
5. Performance is gated on "no worse than upstream". A single `-c` was about 10% slower than upstream (caused by turning huge pages off); fixed as in §5.8, and every gate passes now.
6. Branches: `main` is the C++ Modules line, `upstream/<version>` holds merged upstream releases; merge upstream per milestone, at most a week apart.

## 1. Decisions taken

| Topic | Decision |
|---|---|
| Architecture | per-unit isolation (option C) |
| Scope | C++ Modules only, no header units |
| C library gaps | extend FTLC's own libc; an `x86_64-openkal` target would be a project of its own later |
| Directories | main directories stay; `cppiso/`, `accel/`, `sys/` under the top-level `modules/` |
| Headers | reduce to the minimum; include as little as possible in global module fragments |
| Limit constants | `constexpr` constants of the same names, use sites unchanged |
| Acceleration | deferred checking at `-c` as a switch; a resident compiler optional and off by default |
| Default thread count of `-c` | unchanged |
| Branches | `main` is the C++ Modules line, upstream releases go to their own `upstream/<version>` branches |
| Upstream cadence | merge per milestone, at most a week apart, never in the middle of one |

## 2. Goals and acceptance

| ID | Goal | Acceptance |
|---|---|---|
| G1 | All rules for named modules (`[module]`, `[basic.link]`, `[std.modules]`) | every conformance case passes, rejections are reported in the offending file; header units report "header units are not supported" |
| G2 | FTLC, as an mcpp toolchain, builds `mcpp` | no source changes to `mcpp` or its dependencies; the result passes `mcpp test` and can build FTLC and the example projects |
| G3 | Performance no worse than upstream | §6; thresholds in the plan |
| G4 | Header convergence | a check script: every `#include` in a global module fragment is on the allowed list |
| G5 | Non-module behaviour as upstream | output on six targets byte-identical to the current `upstream/<version>`; self-hosting reaches a fixed point |

G5 has one intended difference: `import std` no longer brings macros (today's behaviour does not conform), so programs relying on it fail to compile.

## 3. Current state (measured)

Machine: 32 threads, always shared with other work (load 20–70); the compared items are measured alternately.

### 3.1 Conformance

| Class | Failing cases |
|---|---|
| Accepted but must be rejected | using a function or type that is not exported; names passed on through an `import` that is not `export`ed; seeing names of a global module fragment; using definitions of a private fragment; importing a partition from outside the module; `export` in an implementation unit or outside a module; `import` after a declaration; using `::printf` after `import std`; macros brought by `import std` / `std.compat` |
| Rejected but must be accepted | same-named non-exported functions and classes of two modules; a module's name equal to a global name elsewhere (default arguments included); a `static` function of a partition used by an in-class member function; `export using ::variable`; a local class member using a namespace alias of the enclosing function |
| Rejected in the wrong place | `export static` reports "name not found" only where an importer uses it |

GCC 16.1 passes 33/35 (no private fragment; internal compiler error on `export using ::variable`).

### 3.2 What blocks building mcpp

`mcpp` is about 200k lines; with its dependencies, 598 C++ and 398 C compile steps. Built as is, it fails after about 14 s. With temporary patches getting past one layer at a time, every compile step passes and the link fails.

| # | Stage | Problem | Also in the original FTLC |
|---|---|---|---|
| K1 | `-c` | `using ::variable;` reports a redefinition (`mcpplibs.mwrap.lua`) | yes |
| K2 | `-c` | a `static` function of a partition is not visible when an importer parses an in-class body (`tinyhttps`) | module problem |
| K3 | `-c` | a member of a local class does not see the namespace alias of the enclosing function (`libxlings`) | yes |
| K4 | `-c` | the C library lacks interfaces (5.7) | yes |
| K5 | link | `Enum::member` lookup fails when a function of the same name exists (`mcpplibs.os`) | only when merged |
| K6 | link | types of the global module fragment of module units "redefine" those of C units (`lua`, `mbedtls`) | only when merged |

The link stops at the error limit; what follows is unknown, and whether the product runs correctly is unverified.

### 3.3 Performance against upstream

Both sides built as releases are (`stage2` with the runtime code cache), against upstream 0.4.28, with a second upstream binary as an A/A control to estimate the noise. Ratios of medians.

| Load | This branch / upstream | Verdict |
|---|---|---|
| Whole compiles: hello, standard headers, `import std` | 0.92–1.02 | equal (noise about ±8% for millisecond loads) |
| 102 compiles of the `train` corpus | 0.99 | equal |
| Compiling upstream's `unity.cpp -O3` | 1.00, peak memory 1690 → 1692 MB | equal |
| **One `-c`: `unity.cpp` / standard headers** | **1.09 / 1.13–1.20** | **fails** |
| 32 concurrent `-c` | 0.56 | better |
| One command building the compiler | 1.02 (2.57 s against 2.51 s) | borderline |
| Binary size | 1.002 | equal |
| Generated programs | byte-identical | same run-time performance |

The cause of the single `-c` result is confirmed: the upstream binary goes from 1.18 s to 1.31 s with transparent huge pages off, the same as this branch (1.32 s).

Remeasured after the fix (`tools/perf.py gate`, ratios of minima): one `-c`, `-E`, `-fsyntax-only` 0.98–1.01, 32 concurrent `-c` 0.60.

The cost comes from synchronous memory compaction and only appears when free memory is fragmented (3 million compaction stalls accumulated on the local machine). On a 4-core CI virtual machine with ample memory, "more than 4 turns huge pages off" made 32 concurrent runs 16% slower, so turning them off also requires fragmentation.

### 3.4 Build speed

| Item | Value |
|---|---|
| FTLC: one command / full `mcpp` build | about 2.0–2.6 s / 6.7 s |
| FTLC: change one implementation unit / one widely imported partition | 2.5 s / 5.4 s |
| `mcpp`: full cold build with GCC 16.1 (for comparison) | 199 s |
| `mcpp`: all steps before the link with FTLC | 29.7 s (load 33–43) |
| `mcpp`: link with FTLC | fails; 5.9 s already at the error, peak memory 4.0 GB |
| Heavy unit `-c`: total / of which imports | 0.63 s / 0.61 s |

### 3.5 Linker and incremental builds

FTLC uses neither LLVM nor a system linker. `-c` generates no machine code; an object is an ELF container with only a `.ftlc.tu` section (the unit record). The link merges all unit records, runs the front end and code generation over the whole program, and writes the executable itself (ELF, Mach-O, PE, Wasm). `-fuse-ld=` is accepted and ignored; `.o`, `.a` and `.so` files of other compilers cannot be linked ([differences.md](../../docs/differences.md)).

Consequence: relinking after changing one unit redoes the front end and code generation of the whole program, which is the floor of incremental builds. Lowering it takes a link that reuses results: a resident compiler (M6, saves the front end) or caching machine code per function (not planned; measure the share of code generation first).

### 3.6 Build performance: now and reachable

Measured on the local 32 threads; the "reachable" column is a target or an inference, not verified.

| Scenario | Reference | Now | Reachable |
|---|---|---|---|
| One compile (against upstream) | 1.00 | 0.98–1.01 | equal |
| 32 concurrent `-c` (against upstream) | 1.00 | 0.56–0.60 | keep |
| Generated programs | upstream | byte-identical | same run-time performance |
| FTLC, one command | upstream about 2.0 s | about 2.0–2.2 s | equal |
| FTLC, full build through `mcpp` | `mcpp` + LLVM 20.6 s | default 6.4 s; `-fdefer-check` 5.8 s; `fast` 3.8 s | about 4 s |
| FTLC, change one implementation unit | — | 2.3 s (the 5.8 / 5.2 / 3.4 s first recorded were full rebuilds) | target ≤ 2.5 s met; ≤ 1.6 s needs the resident compiler |
| `mcpp`, steps before the link | — | default 32 s; deferred 3.7 s | target met |
| `mcpp`, full build (up to the link error, without code generation) | GCC 199 s | default about 37 s; `-fdefer-check` about 28 s; `fast` about 9 s | cold build target ≤ 40 s; code generation time not measured |

Further headroom, most certain first:

1. The per-unit checks of `-fdefer-check` cannot go: with per-unit isolation (M3) the merged parse rejects missing declarations, but not declarations that only another unit completes (§5.8). They run beside the link and share the parsing of what units import instead (§5.8).
2. Skip non-inline function bodies on import: bodies are 16–36% of the heaviest importing units. Only `-c` and the per-unit checks benefit.
3. A resident compiler: saves the front end repeated at link time (about 0.85 s for FTLC, at least 5.9 s for `mcpp`).
4. Lazy BMIs, interface digests: only if N5 is missed.

## 4. Root causes

`-c` only checks and writes a "unit record" (source plus options). At link time all units enter one parser instance with one name table; at the end of a unit some internal names are deleted selectively, and a view filter hides what other units declare. As a result:

- entities record neither their module nor whether they are exported (`export` is read and dropped), so visibility and linkage cannot be decided;
- interface units keep too much so that importers can see the names;
- internal names are deleted at the end of the unit, so bodies parsed later cannot find them (K2);
- during delayed parsing the name table holds declarations of other units (the inferred cause of K5, not located).

Macro leaks are a separate cause: the implementation of `import std` brought the macros of the headers along.

## 5. Design

### 5.1 Options

| Option | How | Verdict |
|---|---|---|
| A patch the current structure | give entities an owner, decide at lookup | changes spread over every lookup path |
| B true separate compilation | each unit emits object code, the BMI serializes the AST | enormous work, loses whole-program optimization |
| **C per-unit isolation (chosen)** | code generation unchanged; the name table rolls back per unit, an import replays an export table | changes concentrate on declaration registration and unit boundaries |

### 5.2 Flow

```
parse the prelude (built-ins, standard library) → take snapshot S0
for each unit u in import order:
    the name table returns to S0
    for each import m of u: replay m's export table
    parse u; settle delayed work within u (instantiations, default member initializers, in-class bodies)
    if u can be imported: extract its export table from the log
after all units → merge cross-unit entities → IR → optimize and generate code (whole program, unchanged)

-c: the same flow, up to u only, without code generation
```

The default changes from "keep everything, delete selectively" to "roll back everything, export what is needed". Entities stay in the arena; an import only registers names again, without copying or reparsing.

### 5.3 Where a name is visible

| Declared in | The unit itself | Importers in the same module | Importers outside |
|---|---|---|---|
| Exported declaration | visible | visible | visible |
| Module purview, not exported | visible | visible | reachable only |
| Internal linkage | visible | not visible | not visible |
| Global module fragment | visible | reachable only | reachable only |
| Private fragment | visible | not visible | not visible |

"Reachable only" means the type is complete and its members usable, but name lookup does not find it. An `import` without `export` is not passed on. ADL has rules of its own in `[basic.lookup.argdep]` and gets separate cases.

Known gap: the table holds at a unit's own declarations, not yet at instantiation. A template is parsed when it is instantiated, in the importer's program, so a name it uses that its unit does not import is found if the providing unit happens to be parsed first (with plain `-c` too). The result then depends on the order of imports.

### 5.4 Points

- **U1 isolation.** Name table insertions, overload chain changes and specialization registrations go into a log; at the end of the unit, roll back to S0.
- **U2 export tables.** Extract exported, module-linkage and reachable records from the log as in 5.3.
- **U3 ownership.** Every declaration records its unit, attached module, linkage and whether it is exported.
- **U4 diagnostics.** The position of `export`, exporting internal linkage, the position of `import`, importing a partition from outside: report at the declaration; handle the global C names and macros of `std` and `std.compat` by ownership.
- **U5 settle delayed work per unit.** Lookup results cached by name are cleared with the unit.
- **U6 cross-unit merging.** Entities are referenced by pointer, so no renaming is needed; only merge entities that units obtain from the same header and duplicate instantiations, keyed by namespace path, name, parameter type string and template arguments.
- **U7 scope.** Only with `-fmodules` at first.

**The biggest risk is in implementing the isolation.** The parser has about 345 container members, 69 keyed by name (lookup caches included) and 109 attaching side properties by entity pointer; the existing rollback log records only 8 kinds of change.

| Implementation | How it fails | Cost |
|---|---|---|
| **C-a one instance with a rollback log (proposed)** | a missed table silently looks up wrong; a checked build compares the name table after rollback and turns this into an error | the standard library is processed once |
| C-b one parser instance per unit | a missing side property fails loudly | the 109 tables must work across instances; `std` instantiations repeat per unit |

The prototype U0 decides.

### 5.5 Directories and modules

```
src/
  lex/ front/ ir/ backend/ arch/ os/ driver/ rt/ support/ plugin/   upstream's structure, with small hooks only
modules/                 code of this fork, apart from upstream's layout
  cppiso/modules/      language semantics (correctness only)
    modules.cppm       export module ftlc.cppiso.modules;
    unit.cppm          :unit      module names, partitions
    linkage.cppm       :linkage   ownership and linkage
    exports.cppm       :exports   export tables, visibility
    parser_modules.cpp module ftlc.front;   module syntax in the parser
  accel/modules/       ftlc.accel.modules   deferred checks, interface digests, BMI
  accel/server/        ftlc.accel.server    resident compiler (optional)
  sys/                 ftlc.sys             operating system interface (the only module including system headers)
tests/                   mtest's standard layout: a directory per kind, data below the kind
  unit/                  FTLC's own modules (imported directly)
  e2e/                   running ftlc as users do: deferred checks, C library
  cts/                   C++ Modules by clause; data in cts/cppiso/module/<clause>/ (basic.link,
                         module.unit, module.interface, module.import, module.glob.frag, …, std.modules)
  bench/                 build time (measured only with FTLC_BENCH=1)
```

The main directories are not reorganized: upstream released three versions in less than a day (65 source files, 51 of them overlapping with this branch), and the first merge had only 3 conflicts precisely because the structure had not changed; `ir/` and `arch/` are independent of the language standard, and the parser handles both C and C++. Clang likewise organizes sources by compilation stage and conformance tests by clause.

| Level | Enforced by | Use |
|---|---|---|
| Directory | convention | grouping |
| `.cpp` implementation unit | draws no boundary | function bodies; changing one recompiles only itself |
| `.cppm` partition | compiler, within the module | split large interfaces; changes reach importers |
| `.cppm` named module | compiler: acyclic dependencies, only exports visible | the boundary of a layer or a feature |
| `mcpp.toml` package | build tool: own dependencies, options, tests | when it can be used or switched on its own |

Rules:

- Directories by feature, not by standard version.
- Dependencies only go `accel → cppiso`.
- Directories under `modules/` correspond to module names (`modules/cppiso/modules` is `ftlc.cppiso.modules`); the `.cppm` files in one belong to that module only; a `.cpp` may be an implementation unit of another module.
- New modules do not use `extern "C++"`.
- Module semantics go into a state class of its own and the parser holds a single pointer, to avoid touching the 6000-line `parser_impl.cppm` again and again.
- Upstream files only get hooks, no moves or splits; module code this branch had written into them moves to `modules/cppiso/`.
- Keep one package. The 7 existing modules wrap their content in `extern "C++"` (62 of 69 interface files) and have dependency cycles; splitting packages requires breaking the cycles first.
- FTLC does not check export visibility yet; the LLVM build guards the boundaries for now.

### 5.6 Header convergence

167 of 179 module units include headers in their global module fragment, most of them added in bulk by the stage 2 conversion script.

| Kind | Now | Treatment |
|---|---|---|
| C standard headers | 1428 includes | delete, use `import std.compat`; macros below |
| Project macro headers | 755 includes | delete the unneeded ones; `X(...)` lists become `.def` files included only by the 2–4 files that expand them |
| System headers | 22 files | gather into `ftlc.sys` |
| Private headers included in the module purview | `codegen_check.h`, `isa.h`, `win64.h`, `pe.h`, generated digest and version headers | keep: they are part of their unit and add nothing to the global module (`codegen_check.h` is a class body fragment, `win64.h` depends on unit-internal declarations) |
| Project headers in global module fragments | `sha256.h`, `version.h` | partitions `ftlc.base:sha256` and `ftlc.driver:version` include them in the purview; the headers stay (`mkembed` shares the former, upstream rewrites the latter on every release) |

Macro replacements:

| Macro | Replacement |
|---|---|
| `SIZE_MAX`, `INT32_MAX` … (about 600 uses) | `constexpr` constants of the same names in a partition that includes nothing; use sites unchanged |
| `errno`, `stderr`, `stdout`, `SIG*`, `E*` (about 200 uses) | functions and constants of `ftlc.sys` |
| `offsetof`, `va_*` | compiler built-ins |
| `NULL`, `assert` | `nullptr`, the project's check function |
| defaults and derived macros of `config.h` | delete `config.h`: build commands name the target with `-DFTL_ARCH_<arch> -DFTL_OS_<system>` (native x86-64 Linux too), `support.cpp` reports `#error` when missing; derived macros expand at use sites |
| host checks of `sanity.h` | included once, in `support.cpp` |

Includes allowed to stay in global module fragments (checked in CI by `tools/check_headers.py`): `ftlc.sys`; units using `setjmp` (a macro, cannot be wrapped); `.def` lists; `sanity.h` in `support.cpp`. Out of scope: `src/rt` (the C/C++ library delivered to user programs; the standard requires it to be `#include`-able) and the plugin interface headers.

**Verification must use LLVM.** FTLC currently brings macros through `import std` and leaks declarations across units: with every C standard header deleted, FTLC still compiles without errors.

The built-ins `_mm_*` have internal linkage under Clang and cannot be `export using`ed, so `ftlc.sys:simd` provides functions of the same names in `Ftl`.

Benefit: fewer duplicate declarations in the global module, so fewer entities to merge during isolation. This work comes before the isolation.

### 5.7 C library gaps (K4)

About 35 names are missing: wrappers of `mount`, `umount2`, `unshare`, `setns`, `mknod`, `mkdirat`, `process_vm_readv`, `reboot`, `lutimes`, `futimesat`; some `SYS_*`, `CLONE_*`, `MS_*`, `IFF_*`, `ioctl` constants; `struct ifreq`; and `iconv_open` / `iconv` / `iconv_close`, which need implementing.

| Approach | Compiles | At run time |
|---|---|---|
| openkal-musl instead of libc | expected to | most missing calls return `ENOSYS`; the mcpp sandbox stops working |
| retarget to `x86_64-openkal` | builds other platform code | the product is an ok image, not a Linux program; a very large job |
| **extend the own libc (chosen)** | yes | as today |

`iconv` covers UTF-8/16/32, ASCII and Latin-1 first; which character sets are really needed is checked during implementation.

### 5.8 Build acceleration

Principle: acceleration does not change semantics, each item can be turned off on its own, `FTLC_ACCEL=off` turns all off; output is the same on and off. Such code lives in `modules/accel/`.

| Item | Content | Measured or expected |
|---|---|---|
| Huge page policy | Huge pages speed a long compile and, when free memory is fragmented, cost a short one more than they save. Where free memory in blocks of 2 MB or more is below 128 MB per CPU (`/proc/buddyinfo`), the compiler starts without them (`PR_SET_THP_DISABLE`) and takes them back once its arenas pass 128 MB, for as long as 1 GB of such memory is free. Otherwise as upstream. Earlier rules: "front ends always without" (single `-c` 10% slower), "without beyond 4 running front ends" (the first four stalled in compaction like the others), "always without while fragmented" (single `-c` 8% and `-O3` 6% slower) | fragmented, against upstream: `unity.cpp -c` 1.04, `-O3` 1.00, 32 concurrent units of standard headers 0.49; 40 small compiles one after another still 1.08 |
| Deferred checking (switch, off by default) | `-c` only preprocesses and records dependencies, the unit record and the BMI; checking happens at link time. `-fdefer-check`: the link checks each unit on its own (in parallel, sharing the parsing of imports, passes cached by the hash of the unit record), accepting and rejecting as `-c` does; `-fdefer-check=fast`: only the whole-program check | measurements in §7 of the plan |
| Interface digest | decide whether importers rebuild by interface content rather than source bytes | less valuable after deferred checking; as needed |
| Skip function bodies on import | do not parse non-inline, non-template bodies | benefit to be measured |
| Resident compiler (optional, off by default) | reparse only changed units, process importers only when an interface changed; requires per-unit isolation | saves the front end repeated at link time (about 0.85 s for FTLC, at least 5.9 s for `mcpp`); may use several GB |
| Lazy BMI | token image plus declaration index, loaded on demand | only if the performance target is missed |
| One process for the whole graph | `mcpp` only hands over a unit list | little left to gain after deferred checking, needs `mcpp` changes; not in this round |

Limits of deferred checking: errors and warnings come at link time (`-W` options are recorded in the unit record and applied at the link); header digests are still recorded, or changing a header would not relink; picking static library members needs a symbol list, obtained by the per-unit check at link time.

The merged parse does not stop "another unit happens to provide the declaration" (a missing `#include` or `import` whose provider comes first in link order); that is upstream behaviour. So `-fdefer-check` checks each unit by default and `fast` gives that up. M3's per-unit isolation (U1, U2) makes the merged parse reject a missing declaration, but not a declaration that only another unit completes: a class definition, a default argument, the body of a `constexpr` function, a deduced return type, an array bound, or the enumerators of an opaque enum. So the per-unit check stays.

Sharing the work of the checks: most of a unit's check is parsing what it imports, and many units import much the same. The units whose checks agree on everything a parse takes from the program as a whole (optimization level, instruction set, language options, `-idirafter` directories, macro prefix maps, link flags, intrinsic macros, the sections of the library to load) are preprocessed and lexed together, then parsed by processes that fork where their imports part. A process parses an import for the units that need it and goes on without it for the rest; where a unit ends, a process is forked that ends the program there. So each unit is parsed after exactly what it imports, and as the last one, as `-c` would, and, within each module, in the order its own check would: what an instantiation finds depends on what was parsed before it, imported or not (the gap in §5.3), so a group takes a unit only where its order of parsing agrees with the unit's for every module, and the rest form further groups. Units of different modules may be parsed either way round; holding their order too would make the checks of `mcpp` parse 2.5 times as much. A unit that does not pass this way is checked alone, which also reports what is wrong with it: diagnostics are those of the per-unit check. A header is preprocessed once, in the first unit that reads it, so a unit takes part only if that unit is one it parses; the rest are checked alone.

The difference from checking alone is that the units of a group are one token stream, so whatever the parser takes from the whole stream has to be part of what a group agrees on. Missing the library sections made it accept a `typeid` or a `std::coroutine_handle` whose header only another unit includes (`tests/e2e/deferred.cpp` covers both). Library declarations loaded by name are those of every unit of the group; a unit that names one asks for it itself.

### 5.9 Branches and upstream

| Branch | Content | Rule |
|---|---|---|
| `main` | the C++ Modules line | changes only through PRs |
| `upstream/<version>` | a merged upstream release, pointing at upstream's commit | never changed after creation; also the baseline for performance and output |
| `master` | the upstream mirror as forked (stopped at 0.4.25) | no commits, no syncing: pushing it triggers the release workflow |

- `main` and `upstream/0.4.28` were created on 2026-12-28, and PR #2 was retargeted to `main`.
- A PR containing an upstream merge must use a merge commit, not squash or rebase, or the next merge loses the common ancestor.
- The default branch becomes `main` after PR #2 is merged.
- Create branches only for releases actually merged. Each upstream release is one squashed commit, so single fixes cannot be picked.
- Cadence: merge at the start of a milestone, at most a week apart, never in the middle. If a merge takes more than half a day, or the fork decides to go its own way, stop merging.

Actual cost of the first merge (0.4.28): 3 conflicts; 1 missing declaration (upstream relies on visibility leaking across units); the seed compiler needs the `const` linkage fix.

## 6. Performance acceptance principles

- **The baseline** is the release build of the current `upstream/<version>`, not an older version of this branch, so the bar does not slide.
- **Comparison:** run alternately on the same machine, with a copy of the baseline as an A/A control; batch short loads up to seconds.
- **Gates:** whole compiles, a single `-c` and peak memory at most 1.02 times the baseline; concurrent `-c` at most 1.0 times; non-module output byte-identical.
- **Building the compiler itself:** there is more code than upstream, so compare one-command builds with a 1.05 limit.
- **The `mcpp` path:** upstream has none, so it gets its own target: full FTLC build ≤ 4 s with deferred checking.
- **Module target:** `mcpp` cold build ≤ 40 s (≤ 25 s with lazy BMIs).

Thresholds and methods are in §1 of the plan.

## 7. Risks

| Risk | Response |
|---|---|
| Incomplete rollback silently looks up wrong | compare the name table after rollback; U0 first, switch to C-b if it fails |
| The link is still a single serial front end, memory already 4 GB | not solved here; record the data |
| Problems after K5 and K6, size unknown | take stock and report as soon as the link gets through |
| The huge page check is Linux only | keep huge pages (upstream behaviour) when `buddyinfo` is unavailable |
| Header cleanup causes upstream conflicts | constants keep their names; run the header check after every merge |
| Upstream changes and isolation touch the same parser code | merge at the start of a milestone; module code moves out of upstream files |

## 8. Open for review

Reviewed (2026-12-28); conclusions in §6 of the plan.
