# Full C++ Modules conformance in FTLC: implementation plan

**Date:** 2026-12-28 · **Status:** in progress · **Design:** [sub-design](2026-12-27-ftlc-module-conformance-design.md) · **Cases:** [`tests/cts/`](../../tests/cts/modules.cpp)

## 0. Conventions

- One PR into `main` per milestone; commit each finished task as a checkpoint.
- Merge upstream at the start of a milestone (§4), never in the middle.
- Run every gate of §1 at the end of each milestone; no merge unless they pass.
- At most one subagent, only when needed (as before).
- Sizes S / M / L are relative.
- Optimizations may be done along the way while moving to C++ Modules + `mcpp`, as long as the gates pass (2026-12-28).
- Tests follow [mtest](https://github.com/mcpp-community/mtest)'s standard layout in `tests/{unit,e2e,cts,bench}`; new tests are written as cases of the matching kind (2026-12-28).

## 1. Acceptance

### 1.1 Method

- Baseline `B`: the current `upstream/<version>` built as releases are (`stage1` → runtime code cache → `stage2`). Candidate `C`: this branch built the same way. Same seed compiler.
- Run alternately on the same machine; a copy of `B` serves as A/A. `FTLC_NOCACHE=1`.
- A load shorter than 0.5 s is repeated in a batch up to more than 0.5 s before comparing.
- Take the ratio of minima and of medians; the minimum decides. If A/A deviates by more than 2%, the run is void and repeated.

### 1.2 Gates against upstream (no worse than upstream)

| ID | Metric | Load | Threshold `C / B` | State |
|---|---|---|---|---|
| S1 | Generated non-module programs | `train` corpus, `-O0`, `-O3`, six targets | byte-identical | met |
| S2 | Whole compile time | hello (C, C++), standard headers, `import std`, corpus, `unity.cpp -O3` | ≤ 1.02 | met (0.92–1.02) |
| S3 | One `-c`, `-E`, `-fsyntax-only` | `unity.cpp`, standard headers | ≤ 1.02 | met (0.98–1.01) |
| S4 | 32 concurrent `-c` | standard header units | ≤ 1.00; target ≤ 0.65 with fragmented memory | met (0.60) |
| S5 | Peak memory | the loads of S2, S3 | ≤ 1.02 | met |
| S6 | One command building the compiler | each side's own sources | ≤ 1.05 | met (1.02) |
| S7 | Binary size | `stage2` | ≤ 1.05 | met (1.002) |

Once S1 differs because of an intended change, it becomes a comparison of the run time of the corpus programs (≤ 1.02), explained in the PR.

### 1.3 Items upstream does not have

| ID | Metric | Threshold | State | Applies from |
|---|---|---|---|---|
| N1 | Conformance cases | only increase; all pass at the end of M4 | 101, no known failures | every milestone |
| N2 | Full FTLC build through `mcpp` | default at most 10% over the current; deferred checking ≤ 4 s | 6.7 s / 3.9 s | from M2 |
| N3 | Change one FTLC implementation unit | ≤ 2.5 s; ≤ 1.6 s with the resident compiler | 2.5 s | from M2; the latter M6 |
| N4 | `mcpp` steps before the link (deferred checking) | ≤ 5 s | 2.9 s | from M2 |
| N5 | `mcpp` cold build | ≤ 40 s | link fails | M5 |
| N6 | Acceleration switches | byte-identical output on and off | — | from M2 |
| N7 | Self-hosting | `stage2` equals `stage3` | met | every milestone |
| N8 | LLVM builds FTLC and the module tests pass | everything outside the known list passes | met | every milestone |
| N9 | Change a non-template, non-`constexpr` function body or a comment in an interface unit | only that unit is compiled; wall time ≤ 1.1x the same change in an implementation unit | 181 units, 7.6-7.9 s | M4b |

## 2. Milestones and tasks

### M0 Gates and existing problems (on PR #2)

| ID | Task | Where | Depends on | Done when | Size |
|---|---|---|---|---|---|
| T0 | Merge the probe cases into `tests/cppiso/module/<clause>/` with an "expected to fail" list; fold in the existing `tests/modules` | `tests/` | — | one command gives the pass count, the list can only shrink | M |
| T1 | Performance script: the method of §1.1 with the loads of S2–S5, S7 | `tools/perf.py`, extending `tools/verify.py` | — | one command gives every ratio and A/A | S |
| Q1 | Huge pages: turn them off only when 4 front ends already run and free memory is fragmented, otherwise as upstream; `FTLC_ACCEL=off` keeps them | `driver/main.cpp`, `support/` | T1 | S3 ≤ 1.02 and S4 ≤ 1.00 | S |
| T2 | CI: on PRs build (FTLC seed and LLVM), compare output, run module and conformance tests; performance only as a loose check with A/A | `.github/workflows/ci.yml` | T0, T1 | PRs get results automatically | M |
| T3 | Merge PR #2 (merge commit), default branch becomes `main` | repository | Q1, review | `main` is the C++ Modules line | S |

### M1 Header convergence

| ID | Task | Where | Depends on | Done when | Size |
|---|---|---|---|---|---|
| H0 | Check script: global module fragments may only `#include` what is on the list | `tools/check_headers.py` | T3 | lists every violation; in CI | S |
| H1 | Delete unneeded includes (project macro headers, C standard headers whose macros are unused) | module units | H0 | LLVM build passes, all gates pass | S |
| H2 | Partition of limit constants with the same names; replace `offsetof`, `va_*`, `NULL`, `assert` | `ftlc.base` | H1 | same, use sites unchanged for constants | M |
| H3 | `ftlc.sys`: system headers, `errno`, signals, standard streams | `modules/sys/`, 22 files | H1 | only `ftlc.sys` includes system headers; six targets pass | M |
| H4 | `X(...)` lists become `.def`; take apart `config.h`, `sanity.h` | `ir/`, `lex/`, `front/`, `support/` | H1 | these headers are gone | S |
| H5 | Private headers with a single user and `version.h` become partitions | `arch/`, `os/`, `support/` | H1 | nothing outside the allowed list | S |

### M2 Small fixes and acceleration switches

| ID | Task | Where | Depends on | Done when | Size |
|---|---|---|---|---|---|
| F1 | K1, K3 | `front/` | T0 | the matching cases pass | S |
| F2 | C library gaps and `iconv` | `rt/` | T0 | every `mcpp` `-c` passes without stub declarations | M |
| F3 | `import std` / `std.compat` bring no macros | `lex/`, `cppiso/` | T0 | the two macro cases pass | S |
| A1 | Deferred checking switch: only preprocess, record dependencies and header digests, write record and BMI; symbol list for archive members; master switch `FTLC_ACCEL=off` | `modules/accel/modules/` | T1 | N2, N4, N6; tests for static libraries and relinking after header changes | M |
| P1 | Measure the share of function bodies in import time; skip them if worth it | `front/` | T1 | numbers recorded here; remeasure if done | S |

### X1 Tests in mtest's layout (between M2 and M3)

| ID | Task | Where | Depends on | Done when | Size |
|---|---|---|---|---|---|
| X1 | Rewrite the three Python runners as mtest cases: conformance to `cts/` (data `cts/cppiso/module/<clause>/`), deferred checks and C library to `e2e/`, new `unit/` and `bench/`; CI uses `mcpp test --no-programs` | `tests/`, `mcpp.toml`, CI | M2 | pass counts equal the old scripts'; the list still only shrinks | M |

### M3 Per-unit isolation

| ID | Task | Where | Depends on | Done when | Size |
|---|---|---|---|---|---|
| L1 | Create `modules/cppiso/modules/`, move the module code this branch wrote into upstream files there, module state in a class of its own. Code motion only | `cppiso/`, `driver/`, `front/` | M1 | output unchanged by the move | M |
| U0 | List the tables keyed by name; prototype of rollback with a comparison check | `front/` | L1 | the non-module corpus gives the same output under "rollback per unit" and the comparison finds no difference; decide C-a or C-b | M |
| U1 | Roll back to the snapshot per unit | `front/` | U0 | same-name entity and partition `static` cases pass | L |
| U2 | Extract and replay export tables | `cppiso/modules/` | U1 | K2, K5, K6 are gone; the `mcpp` link reaches code generation | L |

At the end of M3, take stock of what follows in the `mcpp` link and report, then re-estimate M5.

### M4 Full semantics

| ID | Task | Where | Depends on | Done when | Size |
|---|---|---|---|---|---|
| U3 | Ownership and linkage; record `export` on declarations | `cppiso/modules/`, `front/ast` | U2 | linkage cases pass | M |
| U4 | Visibility and reachability; private fragment; ADL | `cppiso/modules/` | U3 | visibility cases pass | M |
| U5 | Settle delayed work per unit, clear lookup caches | `front/` | U2 | context cases pass | M |
| U6 | Cross-unit merging | `cppiso/modules/`, `ir/` | U3 | same header in several units and templates across units pass | M |
| C1 | Diagnostics (header unit messages included), ownership of the global names of `std` | `cppiso/modules/` | U3, F3 | N1 all pass | M |

### M4b Interface-only BMI

Goal: building from `.cppm` alone is as fast to rebuild as `.cppm` + `.cpp`.

Today the BMI is the unit record, with the whole source text, so any edit of an interface unit rebuilds every importer. The unit record written into the object keeps the whole source (linking is unchanged); only the BMI changes:

- It holds what importers can observe. Function bodies are replaced by a "defined elsewhere" marker unless the function is a template or a member of one, is `constexpr` or `consteval`, or has a deduced return type. The private module fragment and comments are left out. A body with preprocessor directives, or whose braces come from a macro, is kept.
- Its bytes must not change when only positions move. Line numbers for diagnostics go into a side file that the build system does not track; a missing or stale side file only costs accuracy of positions.
- `mcpp` compares a BMI that is not GCC's byte for byte, so no change to `mcpp` is needed.

| ID | Task | Where | Depends on | Done when | Size |
|---|---|---|---|---|---|
| I1 | Write the interface-only BMI and the side file; parse the marker | `modules/cppiso/modules/`, `driver/`, `front/` | U4 | N9; conformance cases and output unchanged | L |
| I2 | Incremental benchmark matrix: body, signature, comment, one line, many lines, new unit, changed import, in interface and implementation units, with upstream alongside | `tests/bench/` | — | one command prints the matrix | S |

The link (whole-program front end and code generation, about 3 s for FTLC's own tree) is the floor for both layouts and is not part of this milestone.

### M5 Building mcpp, final acceptance

| ID | Task | Depends on | Done when | Size |
|---|---|---|---|---|
| B1 | Fix the remaining `mcpp` link and run problems | U6, F1, F2 | `mcpp test` passes (G2) | M–L (unknown) |
| V1 | Full verification and performance report; the `mcpp` built by FTLC builds `mcpp` and FTLC again | B1, C1, U4, U5, A1 | everything in §1 met, N5 included | M |
| P2 | Cheaper importing, only if N5 is missed (planned as lazy BMIs; see the P2 notes) | V1, P1 | N5 | L |

### M6 Resident compiler (optional)

| ID | Task | Where | Depends on | Done when | Size |
|---|---|---|---|---|---|
| R1 | A run-time switch starts a daemon; reparses only changed units; processes importers only when an interface changed; exits when idle; falls back to a normal compile on failure. Linux first | `modules/accel/server/` | U2, U4, V1 | same output on and off; the second half of N3; record resident memory | L |

## 3. Dependencies

An arrow means "can start after".

```
T0, T1                        → T2
T0                            → F1, F2, F3
T1                            → A1, P1
T1 → Q1 → T3 → H0 → H1        → H2, H3, H4, H5
H2, H3, H4, H5 → L1 → U0 → U1 → U2
U2                            → U3, U5
U3                            → U4, U6, C1
U4                            → I1
F3                            → C1
U6, F1, F2                    → B1
B1, C1, U4, U5, A1            → V1
V1                            → P2 (as needed), R1
```

- Critical path: T1 → Q1 → T3 → H1 → L1 → U0 → U1 → U2 → U3 → U6 → B1 → V1.
- F1, F2, F3, A1 and P1 are off the critical path and can interleave with M1 and M3.
- U0 is a gate: if rollback cannot be made complete, switch to C-b and re-estimate U1 and U2.

## 4. Merging upstream

1. Take upstream's latest release and push it as `upstream/<version>`.
2. Create `sync/<version>` from `main` and merge `upstream/<version>`. Resolve conflicts in the style of this branch; keep this branch's workflow files.
3. Update `BASELINE` in `tools/verify.py` and the version in the three `mcpp.toml` files.
4. Run every gate with the new release as baseline. Watch for missing declarations (upstream relies on visibility leaking across units) and new headers.
5. Enter `main` through a PR with a merge commit.

Cadence: at the start of a milestone, at most a week apart. If it takes more than half a day, stop and report.

## 5. Risks and fallbacks

| Risk | Fallback |
|---|---|
| U0 rollback cannot be made complete | switch to C-b (one parser instance per unit) |
| A1's symbol list for static libraries is too expensive | do not defer archive members, check them as usual |
| The H line conflicts too much with upstream | keep only H1 and H3, postpone the rest |
| B1 is larger than expected | a milestone of its own; deliver G1, G3, G4, G5 first |

## 6. Review conclusions (2026-12-28)

1. The thresholds of §1 are accepted: 1.02 for whole compiles and a single `-c`, 1.05 for building the compiler itself.
2. The `mcpp` build path has targets of its own and need not match upstream's one-command time.
3. Huge pages as in Q1.
4. Merge PR #2 after Q1; default branch becomes `main`.
5. Implement in milestone order; commit and update the PR at each node.
6. New code goes to the top-level directory `modules/` (first placed in `src/ext/`, moved out during M3).

## 7. Progress

| Milestone | State |
|---|---|
| M0 | done (PR #2 merged into `main`) |
| M1 | done (PR #3 merged into `main`) |
| M2 | done (PR #4 merged into `main`): F1, F2, F3, A1; P1 measured |
| X1 | done (PR #5 merged into `main`) |
| M3 | done (L1, U1, U2, stock-take, gates; see below) |
| M4 | done (U3, U4, U5, U6, C1, gates; see below) |
| M4b | done (I1, I2; gates; see below) |
| M5 | done; N5 met with P2, N3 with the link-time work; N2 with `-fdefer-check` met later (see "Sharing the parse of the checks") |
| P2 | done: a copy or move asked about in unevaluated operands is expanded once per class |
| Link time | done: a shorter link and build, and the deferred checks beside the link (see "Targets after the link-time work") |
| Shared checks | done: deferred checks share the parse of imports; N2 with `-fdefer-check` 3.95 s median against 4 s (see "Sharing the parse of the checks") |
| Cache across directories | fixed: an interface's identity no longer depends on where files lie, so objects `mcpp` takes from its global cache link from any project directory; acceptance builds had used `--cache off` and missed it |

Merging: one PR per milestone, squashed into `main`.

### M2 measurements (local machine, 32 threads)

| Item | Result | Target |
|---|---|---|
| N1 conformance cases | 51 cases, 17 known failures | only increase |
| N2 full FTLC build through `mcpp` | default 6.8 s; `-fdefer-check` 6.0 s; `fast` 4.3 s | default ≤ 7.4 s met; deferred ≤ 4 s missed |
| N3 change one implementation unit | default 5.8–6.5 s; deferred 5.2 s; `fast` 3.4 s | ≤ 2.5 s missed. The M0 tree takes 5.8 s for the same operation, so M2 did not introduce it; the 2.5 s recorded earlier cannot be reproduced with this method. Later: these were full rebuilds, the method passed `--cache off` to `mcpp build`; see "Targets after P2" |
| N4 `mcpp` steps before the link | default 32 s; deferred 3.7–3.9 s | ≤ 5 s met |
| N6 same output with switches | programs of the module cases byte-identical; both kinds of `mcpp` link report the same errors | identical |

The `mcpp` link still stops at K6 (handled by U2). Link time up to the error: default and `fast` 5.2 s; `-fdefer-check` 24.6 s with a cold cache (1618 units checked one by one), 5.2 s with a warm one. So the full build takes about 37 s by default, about 28 s with `-fdefer-check`, about 9 s with `fast`.

P1: in the heaviest importing units (`-c` 0.3–0.9 s), bodies of imported interfaces are 16–36% (0.08–0.26 s). Skipping is decided after U2: U2 rewrites import handling, so doing it now would mean rework; and only the `-c` checks and the per-unit checks at link time benefit.

Found during M2, recorded for later:

- When one command compiles several module units, an exported declaration is visible without `import` (if the provider comes first). A stage 1 defect, case `module.import/export-needs-import`, handled by U4.
- Running pure preprocessing on one thread slows `-E` of large files by 5% (found by the performance gate); only dependency scans and deferred checks use one thread now.

### Open items

- `mcpp`'s tool cache digests only the tool package's own directory. `tools/mkimage` compiles the lexer and runtime under `../../src`; after changes there the tool is not rebuilt, so a locally built incremental `ftlc` carries a stale library image (one warning, then it lexes from source; no functional effect). CI checks out fresh and is unaffected. M5: make `mcpp`'s tool cache digest cover declared inputs outside the package, or turn image generation into a step of the root package.
- Name isolation at instantiation: a template of a unit that names something the unit does not import is accepted when the providing unit is parsed before it in the importer's program, with `-c` as with the deferred check (design, §5.3; predates the shared checks). Fixing it means looking names up as the template's unit sees them when its members are parsed.

### M3 notes

- U0: one parser instance with per-unit rollback (C-a) is viable: non-module programs stay byte-identical and the compiler self-hosts.
- U1, U2: every unit's main-file names are removed at its end; interface units record them and `import` replays them (exported ones outside the module, all within it). Code of another unit is instantiated with that unit's names in place.
- Declarations attached to the global module (global module fragments, linkage specifications) still merge across units; those attached to a named module do not.
- U5 pulled forward: in-class bodies of an interface unit are parsed before its names go away.
- Entering another unit's view exchanges only the names that differ; before this the one-command build of the module tree was 23-27 % slower.
- Module linkage: functions, variables and classes declared in one implementation unit and defined in another are one entity within their module.
- Left for later: using-directives of interface units are still global; delayed contexts of class and variable templates are only partly covered.

### M3 stock-take: `mcpp` with FTLC (2026-12-28)

- All compile steps and the link pass with no source patches and no stubs. Cold release build: 58 s (same tree with GCC 16.1: 211-236 s; single runs).
- The resulting `mcpp` starts but cannot start subprocesses. Cause, present in upstream 0.4.28: a C++ function pointer passed to an `extern "C"` function written in assembly (`openkal-linux`, `__okl_clone`) stays FTLC's internal function number instead of becoming an address. Ten lines reproduce it.
- Re-estimate of M5: B1 is this conversion plus what running `mcpp test` then finds (M); N5 (cold build at most 40 s) needs about 30 % more.

### M4 notes

- Diagnostics: misplaced module declarations, imports and exports; `export` after a declaration without it; exported using-declarations of names with internal linkage; a partial specialization declared by `export` outside braces.
- Visibility: what only a global or private module fragment declares is not usable by importers; a class defined in a private fragment is incomplete to them; `import std;` declares no C names in the global namespace.
- Delayed work (templates, concepts, `requires` clauses, default template arguments, variable templates, in-class bodies) is read with the names and using-directives of its own module.
- Library declarations, which are read on demand anywhere, are exempt from all module rules.
- Views of another unit's names live on a parser-owned stack, so error recovery and soft failures leave them correctly after `longjmp`.

Known limitations:

- In a unit with `import std;`, an unqualified C name is still found (more lenient than GCC); `::name` is rejected.
- A function with internal linkage (`static`, unnamed namespace) in a header included by several units is one function in the program. Upstream 0.4.28 does the same without modules.
- Exporting explicit specializations and instantiations is accepted, as the draft allows; GCC rejects it.
- `ir/vectorize.cpp` creates two instructions in the arguments of one call, so its output depends on the argument evaluation order of the compiler that built FTLC. A build by LLVM differs from upstream in 2 of 103 outputs; compare with a candidate built by FTLC. Fixed in M5.

### M4b notes

- The compiled interface is the unit record with a reduced source: function bodies become `;` (in a class or at namespace scope) or a mark (definitions out of their class); comments, indentation, empty lines, the private module fragment and the link summary are left out.
- A body stays when importers may need it: templates and members of class templates, `constexpr` and `consteval`, deduced return types, local classes, and bodies whose braces a macro writes or that hold a preprocessing directive.
- `<bmi>.src` beside it keeps the lines of the source for diagnostics. It is read only if it matches the interface, so losing it costs accuracy of positions, nothing else.
- An importer records the hash of each interface it read, and the link compares it with the provider's; the source of an interface is no longer a dependency of its importers. Dependency files name the compiled interface.
- With `-fdefer-check` there is no parse at `-c`, so only comments and blank space are removed.

Measured on FTLC's own tree through `mcpp` (machine under load): a comment or a body change in a widely imported interface compiles 1 unit instead of 181, in the time of the same change in an implementation unit (3.6-4.2 s against 3.5-4.9 s). A change of a signature compiles 182 units as before. `tests/bench/incremental.cpp` compares the two layouts on a generated project.

Gates (CI, against upstream): building the compiler in one command 1.044x (S6, target ≤ 1.05x); single-file compile items 0.996–1.033x (median); binary size 1.007x.

A rebuild that compiles one or two units still spends most of its time in the link, which compiles the whole program from the unit records, as upstream does.


### M5 notes

`mcpp` built by FTLC:

- Starts its subprocesses: assembly that calls or jumps indirectly is now given code addresses for function pointers (x86-64; other targets still warn).
- One silent miscompile of C, present in upstream 0.4.28, broke `xz` decompression (`liblzma`). Calls through a function pointer are dispatched by signature, and an anonymous `typedef struct` was keyed by the struct object. Units share that object only if their definition matches the first one seen under the typedef name; `liblzma`'s encoder and decoder headers give one name to different structs, so each later unit had its own and the call found no target, returning 0. The typedef name now keys the struct, as a tag does. A call whose target is in no `case` still returns 0 without any diagnostic.
- Signal handlers installed by a raw `rt_sigaction` system call (openkal-linux) crashed on delivery, as in upstream 0.4.28: the record held function ids. A function of type `void(int)` or `void(int, T*, U*)`, or a restorer (a `void()` of C linkage written in assembly), converted to a data pointer now gives its code address; a value converted back to a handler type is mapped to the id again. The reverse mapping is applied at the end of the program and only if some id was turned into an address, so other programs compile to the same bytes. Limits: x86-64 only; an address stored by `memcpy`, a union or a static initializer is still an id.
- Its tests needed three front-end fixes, all present in upstream 0.4.28: braces around braces for a `std::initializer_list` of library classes; `std::to_underlying` for a type that is not an enumeration; a member pointer through `decltype` and a member type.

Output no longer depends on the compiler that built FTLC. Where two arguments of one call each emitted instructions (in vectorization, builtins, loop and table folding, nonnull checks and `mulhi` emulation), the code now names the arguments in the order the upstream build emits. A build by LLVM gives the same 103 outputs as upstream (before: 101).

Speed of building `mcpp` (32 threads, free memory fragmented, other builds on the machine, so single figures move by 30 %):

- The compiler asked for huge pages for all its memory. With fragmented memory each fault may stall in compaction, which mostly fails. It now does without them whenever memory is fragmented. Link of `mcpp` (1620 units), same binary: 43–92 s with 65–140 s of system time, against 25–34 s and 7 s without. Cold build: 47–59 s before, 39–50 s without huge pages.
- N5 (cold build at most 40 s) is met only in the quietest runs; to be measured again on an idle machine.
- What remains of the link: parse and semantic analysis of the whole program on one thread (about half), then optimization and code generation. A change in one unit always pays it.

### M5 final verification (V1)

32 threads, shared machine under varying load, fragmented free memory.

Correctness:

- Conformance cases: 189, all pass. FTLC test programs: 10, 221 cases, 0 failures, 2 skipped.
- `mcpp` built by FTLC: its 184 unit test programs pass (2852 cases). Of its 158 end-to-end programs, every case that fails also fails with a GCC-built `mcpp` run the same way on this machine (20 cases, local environment); one more failed once under parallel load and passes alone.
- That `mcpp` builds `mcpp` byte-identically, and self-hosts FTLC to the same bytes as the GCC-built `mcpp` does. The examples build or fail exactly as with the GCC-built `mcpp`.
- Gates S1-S7 on CI against upstream 0.4.28: all met (whole compiles 0.99-1.03x, building the compiler 1.043x, size 1.007x, memory equal, output identical).

Targets:

| ID | Result | |
|---|---|---|
| N3 change one implementation unit | 5.6 s at best (default); a full rebuild, see "Targets after P2" | missed |
| N4 steps of `mcpp` before the link, deferred checking | 5.2 s under load | marginal (target 5 s; 3.7-3.9 s in M2) |
| N5 `mcpp` cold build, default | 51.6-54.6 s | **missed** (40 s) |
| N5 with `-fdefer-check` | 95 s cold, 45 s with a warm check cache | missed: the link checks every unit |
| N5 with `-fdefer-check=fast` | 38.2-39.4 s | met, without the per-unit checks |
| N9 body in an interface unit, default | 1 unit; 1.01-1.09x an implementation unit | met; with deferred checking importers recompile (bodies stay, see M4b) |

N2 was not re-measured on an idle machine (16-20 s under load against 6.8 s idle in M2).

Why N5 was missed at V1:

- 57 of the compiler invocations need more than 500 MB and take 237 of the 589 CPU seconds. Most are implementation units of `mcpp`'s build preparation module: importing alone is 93% of their time and about 790 MB, although the 150 interfaces are 1.4 MB of text.
- A single `import mcpp.manifest` costs 296 MB and 0.85 s; `import std`, which the compiler loads on demand, 38 MB and 0.03 s.
- The cost is instantiation: a class template named by an imported declaration is instantiated, its members' trailing requires-clauses are evaluated at once, and the type trait probes in them build whole expressions (member-wise copy of large structs with its cleanups) that stay in the AST arena.
- Ways to lower it considered then: lazy BMIs, so that unused declarations are not parsed; evaluating member constraints when the member is used; releasing what a probe builds.

### P2 notes

Profiling a heavy unit showed that reading the interfaces is not the cost, so lazy BMIs would not have lowered it. In one such unit, of 70678 member-wise expansions of a class copy or move, 69120 were in unevaluated operands (`noexcept`, type traits, `requires`), for only 1839 distinct combinations of class and kind.

The front end now remembers, per class and kind of copy or move, whether such an expansion may throw, and gives a few nodes with the same type and value category the next time. It remembers only an expansion that those nodes can stand for and that succeeded without diagnostics, access checks, substitution failures or temporaries whose destructor may throw; every other one is expanded again, as before.

M5 and P2 compilers alternating, three runs each, keeping only runs the machine stayed idle for:

| Item | M5 | P2 |
|---|---|---|
| Heavy implementation unit (`-c`) | 1.0-1.3 s, 934 MB | 0.41-0.44 s, 230 MB |
| N5 `mcpp` cold build, default | 37.9-39.4 s | 30.0-32.3 s: **met** (40 s) |
| CPU time of that build (user) | 379-390 s | 261-273 s |

- M5 itself is just under 40 s on an idle machine: the 51.6-54.6 s above were mostly load. The target holds on an idle machine only; with other builds running, both compilers exceed it (P2 up to 52 s).
- The figure of 25 s the design gives for lazy BMIs is not reached.
- Both compilers build the same `mcpp` binary. Outputs stay identical to upstream (103 of 103), stage 2 equals stage 3, the FTLC tests pass (222 cases, 2 skipped, one of them new: `tests/e2e/language.cpp`), and the 184 unit test programs of `mcpp` pass with the P2 compiler (2852 cases).

### Targets after P2

32 threads, `main` after P2, runs on an idle machine.

| ID | Result | Target | State |
|---|---|---|---|
| N1 conformance cases | 189, all pass | all pass | met |
| N2 full FTLC build through `mcpp` | default 6.6-6.8 s; `-fdefer-check` 6.8-6.9 s; `fast` 4.5-4.8 s | default ≤ 7.4 s; deferred ≤ 4 s | default met, deferred **missed** |
| N3 change one implementation unit | 2.64-2.72 s, default and `fast` | ≤ 2.5 s | **missed** by about 0.2 s |
| N4 `mcpp` compile steps before the link, deferred | 2.7-2.8 s | ≤ 5 s | met |
| N5 `mcpp` cold build | 30.0-32.3 s | ≤ 40 s | met |
| N6 same output with switches | identical (M2) | identical | met |
| N7, N8 self-hosting, LLVM build | checked by CI | | met |
| N9 body in an interface unit, default | 1 unit, 1.01-1.09x (V1) | ≤ 1.1x | met |

- The N3 figures recorded before (5.8 s in M2, 5.6 s at V1) were full rebuilds: `--cache off` makes `mcpp build` recompile every unit. A rebuild without it compiles the changed unit and links.
- N2 and N3 are both the link, about 2.2 s for FTLC's own units: parsing and analysis take about 1.0 s on one thread, optimization and code generation about 0.9 s. A rebuild of one unit is that plus about 0.35 s of `mcpp`.
- Tried without enough gain: more than 12 threads; building FTLC with `--pgo-train` on itself (link 1-3% faster, not adopted); the compiler built as releases are (same link time when measured here; about 6% faster when measured again, see below).
- The resident compiler (M6) would save the parse of unchanged units, which is enough for N3. It does not help N2, a cold build.

### Targets after the link-time work

32 threads, runs on an idle machine, `mcpp` 2026.12.22.1. The compiler is FTLC built by FTLC as releases are (`tools/perf.py build`), the form users get.

| ID | Result | Target | State |
|---|---|---|---|
| N1 conformance cases | 189, all pass | all pass | met |
| N2 full FTLC build through `mcpp` | default 6.3-6.5 s; `-fdefer-check` 5.7-5.9 s; `fast` 3.8-3.9 s | default ≤ 7.4 s; deferred ≤ 4 s | default and `fast` met, `-fdefer-check` **missed** |
| N3 change one implementation unit | 2.21-2.34 s (11 runs, default and `fast`) | ≤ 2.5 s | met |

What changed:

- One job for each physical core, also where the cores differ in their number of threads; the units' module declarations and hidden names are scanned in parallel; fewer strings are built while the library image is used.
- `build.mcpp` runs the two generators at once, and `mkimage` takes half the time.
- The checks of `-fdefer-check` run beside the link, on half the jobs while the link is working and on all of them afterwards. The FTLC link alone goes from 5.2 s to 3.7-3.9 s; inside a full build it goes from 4.9 s to 4.0 s, and the build from 6.6-6.8 s to 5.7-5.9 s (measured in turn under the same conditions). A fixed number of jobs does worse: for the link alone 23 gives 4.2-4.6 s and 8 gives 3.9-4.5 s.

A `-fdefer-check` build still costs more than a `fast` one by what the checks do not fit beside the link. They take about 47 s of processor time, mostly parsing the imported interfaces again for each unit. The checks cannot be dropped (design, §5.8), so the next step is to share that parse between them.

### Sharing the parse of the checks

Units whose checks agree on the whole-program settings are parsed together, by processes that fork where their imports part. Within each module the units are held in the order each unit's own check would parse them (design, §5.8). A unit the shared check does not pass is checked again alone.

| Operation | Before | Shared |
|---|---|---|
| FTLC link alone, `-fdefer-check` | 3.8-4.0 s | 2.4-2.7 s |
| `mcpp` link alone, `-fdefer-check` | 19.6-23.2 s | 10.8-11.3 s |
| N2 full FTLC build, `-fdefer-check` | 5.3-6.6 s | 4.1-4.3 s (target ≤ 4 s: **missed**) |

The `mcpp` link was timed before the order rule. The rule holds the order within a module only, which adds 0.1 % to the parse work there; holding the order of every unit would have made it 2.5 times as large.

Checked on the final code: the accept or reject of 120 deleted imports and includes is the same as with `-c`; the output of 103 compiles is unchanged; self-hosting gives identical stages; `mcpp` built with and without `-fdefer-check` gives the same bytes.

What was left of N2 was the link itself, the checks that do not fit beside it, and the work before the link. Two changes followed:

- A dependency scan leaves an embedded file unread. The unit that embeds the library image took 0.13 s to scan and now takes under 0.01 s.
- `mkimage` no longer writes the library image a second time, as a 26 MB string literal for compilers without `#embed`: FTLC and Clang, which build these sources, both have it. `build.mcpp` waits for `mkimage` before anything else starts.

Full builds with `-fdefer-check`, in turn on an idle machine, with the compiler built as releases are:

| Change | Median before | Median after | Runs each |
|---|---|---|---|
| Scan leaves embedded files unread | 4.01 s | 4.01 s | 7-8 |
| No string literal | 4.01 s | 3.95 s | 12 |

The gain first reported for the scan change (4.02 to 3.97 s) did not reproduce. **N2 is met**: median 3.95 s, range 3.92-4.01 s, 11 of 12 runs at most 4 s. The margin is about 1 %.
