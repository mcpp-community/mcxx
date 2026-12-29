# FTLC performance design: build speed and run speed

Date: 2026-12-29, revised the same day after review. Status: approved. Adds a performance stage (P) after the module conformance work.

## 1. Goal

FTLC built from this repository, compiling C++ Modules, beats Blood 0.0.25, Clang 23.1.6, GCC 16.1.0 and the latest upstream FTLC (0.5.1 today), for builds (clean and after edits) and for the programs it produces.

**Matching the best competitor is the floor, not the goal.** The method is optimization from the machine's point of view: what the caches, the TLB, the branch predictor, the vector units, the allocator and the cores actually do.

| | Floor (must) | Target (aimed at) |
|---|---|---|
| Build, every scenario | no slower than the best (3% noise band) | clean builds and edits at least 2x faster than the best; large-project edit at most half of Clang's time |
| Run, every workload | no slower than the best | geometric mean at most 0.8x the best; container- and allocation-heavy workloads at most 0.8x |

A workload where the floor is not yet met is listed with its cause and the work that addresses it.

The run target is not yet backed by measurement: with every aim of section 7 reached, the five workloads measured so far come to a geometric mean of about 0.9x the best. Reaching 0.8x needs more from the whole-program work (R4, R5) than anything shown here.

## 2. Baseline

i9-13900K (8 performance cores, 16 efficiency cores, 2 MB L2 per performance core, 36 MB L3). The machine is shared; the notes say when it was loaded. All builds of one program printed the same output.

### 2.1 Run speed, mostly idle, minimum of 9 (seconds)

| Workload | Clang (libc++) | GCC | FTLC | FTLC 0.5.1 | Blood |
|---|---|---|---|---|---|
| nbody (floating point) | **0.540** | 0.595 | 0.587 | 0.591 | 0.559 |
| trees (allocation) | 1.248 | 0.818 | 0.350 | 0.344 | **0.286** |
| words (hash map, short strings) | 0.713 | 0.657 | 0.361 | 0.362 | **0.299** |
| sort | 0.714 | 1.647 | 0.292 | **0.291** | 0.333 |
| sieve | 0.636 | 0.641 | **0.585** | 0.586 | 0.618 |

FTLC trails Blood by about 5% (geometric mean): behind on trees and words, ahead on sort and sieve. Upstream 0.5.1's new vectorizer does not change these five.

Minima are used because single-threaded timings vary widely with the machine's load: sieve showed two levels, 0.59 s and about 1.1 s, also when pinned to one performance core.

### 2.2 Build speed

One file, 215 lines, headers, seconds:

| | Clang | GCC | FTLC | 0.5.1 | Blood |
|---|---|---|---|---|---|
| release, clean | 0.62 | 1.70 | **0.025** | **0.021** | 1.34 (edit: 0.90) |
| debug, clean | 0.44 | 0.72 | **0.018** | **0.020** | 0.73 (edit: 0.34) |

200 generated modules, headers form for C++ (one process per unit, 32 at once, then a link), release:

| | clean | comment | body | signature |
|---|---|---|---|---|
| Clang | 8.15 | 0.42 | 0.42 | 0.48 |
| GCC | 17.7 | 0.92 | 0.87 | 0.83 |
| FTLC | **0.45** | 0.21 | 0.22 | 0.20 |
| FTLC `--cache` | 0.57 | **0.17** | 0.19 | 0.20 |
| FTLC 0.5.1 | 0.55 | 0.21 | **0.18** | **0.18** |
| Blood | 9.0 | 6.8 | 6.9 | 7.4 |

The same program written as C++ modules, built by `mcpp`, release:

| | clean | comment | body | signature |
|---|---|---|---|---|
| GCC | 15.5 | 1.04 | 0.97 | 2.84 |
| Clang | 5.57 | 1.01 | 1.20 | 1.20 |
| FTLC | 1.73 | 0.39 | 0.41 | 0.43 |
| FTLC `--cache` | 1.70 | **0.34** | **0.37** | **0.41** |
| FTLC `-fdefer-check=fast` | **1.19** | 0.37 | 0.38 | 0.43 |

FTLC compiles these modules in one command in 0.5 s, as fast as the headers form. The rest of the 1.7 s is the build flow.

`mcpp` itself (1621 translation units with its dependencies), idle, two runs each:

| | clean | one implementation unit | comment in `diag.cppm` |
|---|---|---|---|
| FTLC | 34-36 | 8.8-9.2 | 8.6-8.7 |
| FTLC `=fast` | **15.5** | 8.7 | 8.6-8.7 |
| Clang | 107-119 | **1.9** | 29 |
| GCC | 220-224 | 4.5-4.7 | **3.0-3.1** |

Clean builds are without `mcpp`'s global cache; with it FTLC takes 21 s. The implementation-unit edit adds a function with external linkage: an unused static one is dropped, and GCC and Clang then do not link again. Incremental runs follow one change and its reversal, because the first builds after a change of cache mode redo more than the change. FTLC's link there takes 7.7 s and peaks at 6.5-6.9 GB; the largest Clang or GCC process stays near 1 GB.

FTLC building itself, medians of 7 (idle):

| | upstream 0.4.28 | this repository |
|---|---|---|
| one command, compile only | **1.99** | 2.11 |
| one command, with the generators | 2.96 | **2.87** |
| `mcpp`, default / `=fast` / `-fdefer-check` | (as above) | 6.06 / 3.92 / 3.99 |
| after changing one file | **1.99** (rebuilds all) | 2.40-2.60 |

### 2.3 Where we stand against the floor

| Area | State |
|---|---|
| Clean builds against Clang, GCC, Blood | met, by 3x or more |
| Edits on small and medium programs | met |
| Edits on a large project | **not met**: one implementation unit of `mcpp` takes 4.6x as long as with Clang and 1.9x as with GCC; a comment in a widely imported interface 2.8x as long as with GCC |
| Building itself, against upstream | **not met**: 6% in one command (3% ahead with the generators), 1.3x to 2x through `mcpp` |
| Run, against Clang and GCC | met on trees, words, sort, sieve; **not met** on nbody (9% behind Clang) |
| Run, against Blood | **not met** on trees (22%), words (21%), nbody (5%) |

## 3. Where the time goes

1. **The link compiles the whole program again.** `-c` writes a unit record; the link lexes, parses, analyzes, lowers, optimizes and generates code for everything. For FTLC's own sources that is 2.2 s: front end about 1.0 s on one thread, optimization and code generation about 0.9 s. For `mcpp` it is about 8 s of the 9 s an edit of one unit takes.
2. **The code cache covers only the back half.** `--cache` reuses the machine code of unchanged functions (x86-64 only). It is consulted after inlining and argument propagation (`src/ir/pipeline.cpp`), so everything from lexing to those passes is redone. On the 200 modules it saves 10-15% of wall time and a third of CPU time.
3. **The build flow repeats work.** `mcpp` scans every file, runs `-c` per unit (which checks the unit), then links, which does the front end again ([mcpp#1169](https://github.com/mcpp-community/mcpp/issues/1169)).
4. **Single files are near the floor.** 26 ms for the five-workload program: lexing 2, parsing and analysis 13, code generation 9.

## 4. Measured headroom (prototypes)

Built with FTLC, pinned to one performance core, compared in turn under the same conditions. They are prototypes: fixed capacity or no erase, to show what the layout can do, not finished containers.

**Hash maps, large table** (4 million random `u64` keys inserted, 8 million lookups; minimum of 9, loaded):

| | seconds |
|---|---|
| `std::unordered_map`, Clang (libc++) | 1.548 |
| `std::unordered_map`, FTLC today | 0.428 |
| Blood `Map` | 0.340 |
| SIMD index over nodes that never move | **0.249** |
| SIMD flat table | **0.205** |

**Hash maps, short string keys** (the words workload; minimum of 15, loaded):

| | seconds |
|---|---|
| `std::unordered_map`, FTLC today | 0.588 |
| Blood `Map` | 0.545 |
| key of up to 16 bytes inline in the slot, value in a node that never moves | **0.375** |
| key and value inline | **0.327** |

A plain SIMD table that keeps the key out of line was no faster than today's map here (0.39 s against 0.37 s): with 44 thousand short keys the cost is hashing and comparing them, so the layout of the key matters, not the table alone. The loop without any table takes 0.08 s.

**Small allocations** (trees): per-thread free lists in place of the current `malloc` take 0.322 s against 0.350 s idle (Blood 0.286), and 0.327 s against 0.458 s pinned on a loaded machine (Blood 0.320).

**Profile-guided builds** (`--pgo-train`): no gain on nbody or words.

## 5. Optimization techniques, by level of the machine

| Level | Technique | Run / build | Evidence | Priority |
|---|---|---|---|---|
| Data caches | Open-addressing tables with SIMD control bytes; short keys inline; nodes in slabs ([Boost.Unordered](https://www.boost.org/doc/libs/1_85_0/libs/unordered/doc/html/unordered.html), [internals](http://bannalia.blogspot.com/2022/11/inside-boostunorderedflatmap.html), [index structures](https://martin.ankerl.com/2026/09/09/hash-map-index-structures/)) | run, build (compiler's own maps) | section 4 | 1 |
| Allocation | Thread-local size classes, fast path inlined at the call site, sized deallocation, checks only in hardened builds | run, build | section 4 | 1 |
| Data caches, TLB | Index-based and struct-of-arrays AST and IR, per-phase arenas, huge pages for the arenas (the system gives them on request only), releasing what checks build | build, memory | link of `mcpp` peaks at 6.5 GB; [AST layout study](https://repository.tudelft.nl/file/File_5748302e-41df-4214-b489-32eca09e39bf?preview=1) | 2 |
| Threads | Parallel front end for independent units; parallel writing; schedule long jobs on performance cores first | build | front end is one thread today | 2 |
| Incremental | Resident compiler with snapshots; content-keyed function cache earlier in the pipeline; patch the executable in place with padding, as Zig does ([devlog](https://ziglang.org/devlog/2026/): rebuilds of about 0.25 s after a 36 s first build) | build | section 3 | 1 |
| Instruction fetch, branches | Function and block layout from profiles; hot/cold splitting; apply to the compiler binary ([BOLT](https://jnamaral.github.io/CDOL/papers/PanchenkoCGO19.pdf): about 15% on a PGO+LTO Clang) | build, run | FTLC's PGO on itself gave 1-3% at the link | 3 |
| Vector units | SLP and loop vectorization (upstream 0.5.x), SIMD in string and lexing routines, vectorized partitioning for comparison sorts | run, build | nbody is 9% behind Clang | 2 |
| Execution | Instruction selection and scheduling on hot loops; devirtualization and escape analysis using the whole program (stack allocation of objects that do not escape) | run | to be measured per kernel | 3 |
| Operating system | Fewer processes (one invocation per target), forked snapshots, mapped output | build | 0.5 s against 1.7 s for G-200 | 1 |
| Debug back end | Single-pass code generation ([TPDE](https://arxiv.org/pdf/2505.22610): 8-26x faster than LLVM `-O0`) | build | FTLC `-O0` is already about 20 ms per small file | not planned |

Figures from the linked sources are theirs, not measured here. Section 9 covers hardware-specific work and GPUs.

## 6. Build speed work

| ID | Work | Effect aimed at |
|---|---|---|
| B1 | Build flow: one compiler invocation for all units of a target, or at least one batched scan, and `-c` that only records. Needs a toolchain capability in `mcpp` (mcpp#1169). Diagnostics stay those of per-unit checking, proven by the deleted-import tests. | modules build through `mcpp` near the one-command time (1.7 to about 0.5 s on G-200) |
| B2 | Code cache on by default for links; skip the link when the token stream is unchanged and nothing depends on line numbers. | comment edits near zero |
| B3 | Resident front end: the parsed program kept in a process forked at a unit boundary (the mechanism of the shared checks). On a change, resume before the changed unit. The order of units is kept (moving edited units last would need output that does not depend on the order). | the parse of the units before the edit |
| B4 | Code generation and linking that redo only what changed: per-function code kept in the server, the executable patched in place. | the remaining floor of B3 |
| B5 | Parallel front end for units that do not depend on each other. Needs a thread-safe AST and interner. | clean builds and links of large projects |
| B6 | Compiler's own data layout, maps and allocator (section 5), and a profile-guided, layout-optimized release build. | every build |

B3 starts with a measurement: `--time` on the `mcpp` link gives what remains after the front end (lowering, whole-program passes, writing), which B4 has to remove.

B2 as built (M5). A link of object files keeps its last two outputs by default, and writes one again when the unit files differ only in comments, or in indentation and empty lines after the last position read in that file. The link records the positions its own front end reads, so instantiations count. With `-g`, sanitizers or a diagnostic from the link, the files are compared byte for byte. The function code cache stays opt-in: it costs time on a clean build.

Measured idle, `mcpp` 2026.12.22.3 (1627 unit files) built through `mcpp`, one comment line inserted in `diag.cppm`:

| | without | with |
|---|---|---|
| edit, three runs (s) | 10.7, 11.5, 11.1 | 1.43, 0.95, 0.95 |
| the link alone (s) | 7.2 | 0.05 |
| a link that misses, median of 5 (s) | 7.19 | 7.30 |

What remains of an edit is `mcpp`'s planning and the one compile. `mcpp` 2026.12.29.1 does not build with FTLC yet: the bundled C library lacks `pselect`, which its in-process `ninja` calls.

B3 measured (M6). The measurement found two faults in the link that cost more than a resident server would have saved on a debug build:

- `mcpp` compiles `std.cc` and `std.compat.cc` with `-O2` in every profile. A link takes the highest level of its objects, so a debug build was optimized as a whole. Objects of `std` and `std.compat` no longer count.
- A presumed line walked back through every `#line` before it. Debug information asks for one per row, and `mcpp`'s generated sources each start with a `#line`. The marks are now searched file by file (`modules/accel/modules/line_marks.cppm`); the executable is the same bytes.

Idle, `mcpp` 2026.12.22.3, one link, seconds:

| | lex + preprocess | parse + analysis | lowering | optimize + codegen | write | total |
|---|---|---|---|---|---|---|
| debug, before | 0.44 | 3.39 | 0.21 | 2.97 | 3.06 | 10.1 |
| debug, `std` does not count | 0.42 | 3.29 | 0.20 | 0.42 | 2.50 | 6.8 |
| debug, and marks searched | 0.42 | 3.25 | 0.20 | 0.42 | 0.13 | 4.4 |
| release | 0.43 | 3.33 | 0.19 | 3.09 | 0.07 | 7.1 |

One implementation unit edited (a function added), debug profile, built through `mcpp`, three runs, seconds:

| before | `std` does not count | and marks searched | Clang 23.1.6 |
|---|---|---|---|
| 11.0, 11.1, 11.1 | 8.0, 10.6, 8.1 | 6.0, 6.0, 5.9 | 3.4, 3.4, 3.3 |

What this means for M6's acceptance (half of Clang's time):

- `mcpp` alone takes 0.75 s when nothing changed.
- Release: a resident front end removes about 3.8 s of the link and leaves about 3.2 s of back end. Half of Clang's 1.9 s cannot be reached without reusing generated code (B4) and a cheaper `mcpp` run.
- Debug: what a resident front end leaves of the link is about 0.8 s, so about 1.8 s per edit is within reach, against a target of 1.7 s.
- Either way the server must give the bytes of a clean build. Moving an edited unit to the end of the order, as B3 says, needs output that does not depend on the order, which FTLC does not have today. Keeping the order means parsing again everything after the edited unit.

B3 measured again with `mcpp` 2026.12.29.1. Its link took 20 s and 12.7 GB with FTLC, and a one-unit edit 22 to 36 s. The cost was not in the front end but in code that grew with the square of the number of objects alive: every site that may throw lowered the destruction of everything alive there again. `cli::command_tree`, one expression with about 600 temporaries, lowered to 1.34 million instructions with 920,000 calls; a program with 400 objects alive had 5 to 10 MB of code. Upstream does the same.

- The sites of a function now share the blocks of their cleanups: one block for each step and each block that follows it (`Lowerer::unwind_chain`). The front end keeps one expression for each object, temporaries included, which is what a step is known by. A cleanup that parks the pending exception keeps it in two slots and ends in a shared block that restores it.

Idle, one link of `mcpp` 2026.12.29.1, release profile:

| | wall | CPU | peak memory | optimize + codegen |
|---|---|---|---|---|
| before | 20.2 s | 162 s | 12.7 GB | 13.2 s |
| shared cleanups | 8.7 s | 75 s | 7.3 GB | 3.2 s |

What is left: the front end, 4.3 s on one thread (B3), and code generation, where more than 12 threads add CPU time and no speed on a machine with performance and efficiency cores.

M7, memory. The same link peaks at 7.2 GB. A Clang debug build of the compiler grows its heap by 12.7 GB linking it: about 3.3 GB for the IR (inliner clones and lowered instructions about 1 GB each), 2.75 GB for the AST (released after lowering), 0.9 GB for copies of header statics and 0.8 GB for preprocessing and lexing.

- A link gives each later unit a copy of a header's statics. Variables in unnamed namespaces of the units' own files were copied too: 61,000 copies, arrays of up to 256 KB among them, none reachable by any unit. Only headers' statics are copied now, and the peak is 6.6 GB.

M7, memory, measured again: the link peaks at 6.1 GB. Lowering starts with the AST in the arenas (2.3 GB, released when it ends) and 0.6 GB of other front-end objects. Lowering adds about 1.1 GB of IR and inlining another 1.1 GB (12 million instructions become 20 million), and code generation about 0.5 GB of heap. Halving the peak needs lowering and code generation that go function by function and release each tree and body as they go. Not started.

M7, front end. A sampled profile of the same link showed three costs that grow faster than the program. Each is now bounded by what it needs, and the link's output is the same bytes:

- Moving the current function's recorded calls past new temporaries scanned every call recorded, up to 70,000 of them: 97 million entries looked at in the first 16,384 moves, 145,000 now.
- The link's end-of-unit fixpoint spelled the signature of every address-taken function again on each pass. Each function's is made once.
- Each element of an initializer list put every temporary alive into a new hash map, though it uses at most a few: 8 million insertions in the first 4,096 elements. They are looked for from the newest.

`parse + sema` of the link went from 4.58 to 4.15 s (best of 6 in turn, machine loaded), the whole link from 8.96 to 8.58 s.

B3, what a resident front end can give. One release edit of one implementation unit through `mcpp`, machine loaded (load about 20):

| | `mcpp` around `ninja` | compile the unit | link | total |
|---|---|---|---|---|
| FTLC | 1.2 s | 0.2 s | 12.8 s | 14.2 s |
| Clang 23.1.6 | 1.2 s | 2.2 s | 0.5 s | 3.9 s |

The gap is the whole-program link; `mcpp` costs both the same. The link parses 1,925 units in 4.0 s: `mcpp`'s own 581 take 1.5 s (mean 2.6 ms, largest 132 ms), and the 604 C units of the dependencies, parsed last, take 1.1 s. A server that resumes before an edited unit of `mcpp` would parse 2.7 s again on average (median 2.9 s), so it saves about a third of the parse; with the C units moved first, about 59%. The "about 1 s" of the table above needs the edited unit last, so output that does not depend on the parse order, which FTLC does not have. B3 is not started: by itself it would take such a release edit from about 11 s to about 8 s (idle, estimated), where Clang takes 3 s.

B3 as built (M6), `modules/accel/modules/resident.cppm` and `resident_parse.cpp`, opt-in with `FTLC_RESIDENT=1` on Linux.

- A link records a hash of each unit's text. Where a unit differs from the last link's, and at least an eighth of the units come before it, the parser forks at that unit's boundary. The child keeps the parsed state and listens on a socket only the user can reach.
- The next link of the same command, with the same compiler and `FTLC_` variables, sends it the output's name, its environment and its standard streams (build tools change some variables on every run). A fork of it reads and lexes the program again, checks that what it has parsed is unchanged (tokens, attributes, the plan's per-unit data, each unit's flags), lays the rest over the tokens left to parse, and finishes the link. Anything else, and any error, leaves the link to run whole, which makes a new process.
- The order of units is kept, so the output is the bytes of a clean link. Two things needed for it: the plan leaves room in its line numbers, so that a unit can grow without moving the lines of what was parsed; and the resumed link gives each string literal the number a whole link's lexer would, which is the order the executable holds them in. The link without `FTLC_RESIDENT` is unchanged.
- The link cache keeps what a resident process links, so a comment edit after it is still served from the cache.

FTLC linking its own 203 units (load 6 to 10):

| edited unit | whole link | resumed | parse + analysis, whole and resumed |
|---|---|---|---|
| 196th | 1.9 to 2.0 s | 1.2 to 1.3 s | 1.45 s, 0.11 s |
| 103rd | 1.9 to 2.0 s | 1.9 s | 1.45 s, 0.80 s |

The process held 0.8 GB. What is left of a resumed link is lexing (0.1 s), the units after the edit, lowering and code generation (1 s). The units after the middle of FTLC hold most of its front-end work, so an edit there gains little: that needs the edited unit last (output that does not depend on the order) and B4.

## 7. Run speed work

Replace what is slow, rather than tune around it.

| ID | Work | Aimed at |
|---|---|---|
| R1 | `std::unordered_map`, `set` and the `multi` forms: a SIMD-indexed open-addressing table over nodes in slabs, keys of up to 16 bytes inline in the slot, a multiply-mix hash. References stay valid across rehashing and the bucket interface is kept, so programs behave as before. | words to 0.7x of Blood, large tables to 0.75x |
| R2 | A flat container that keeps values in the slots, as an explicit choice (`ftl::flat_map`-style name or a flag), not the default: a program that holds a reference across an insert would read freed memory. | words to 0.6x, large tables to 0.6x |
| R3 | Allocator: thread-local size classes, inlined fast path, sized delete. | trees to parity, then below with R5 |
| R4 | Vectorizer and value numbering: port upstream 0.5.x where kernels show a gain; compare the nbody loop with Clang's. | nbody to parity or better |
| R5 | Whole-program optimizations no per-unit compiler has: devirtualization, stack allocation of non-escaping objects, layout of data whose address does not escape. | allocation-heavy and object-oriented kernels |
| R6 | Strings, formatting, number conversion, comparison sorts: SIMD routines. | new kernels of M1 |

R4, first part. With the benchmark's flags, idle, nbody took 0.59 s against Clang's 0.54 and the streams pipeline 0.83 s against 0.76; every other run workload was level with the best or ahead of it (table below). Three causes and a limit:

- A running maximum of `int` whose result is widened after the loop was computed in 64-bit lanes: the comparison with the running value counted as a reason to widen the accumulator. Only a test against a value the loop does not change counts now.
- Unrolled by hand, nbody ran slower. Of `dx*dx + dy*dy + dz*dz` the pair vectorizer packed the `y` and `z` terms, whose loads cross the two stores of the position update. The two terms of the inner addition are tried first now.
- In the unrolled block an address is written several times, and a store was paired only with the next one in address order. It is paired with the nearest store of the following 8 bytes.
- The outer loop was 11 instructions over the unroller's nest limit (651 against 640). The limit is 768.

Measured in turn with the build before it: nbody 0.59 to 0.56 s, level with Blood; the pipeline 0.81 to 0.73 s, ahead of Clang. What is left of nbody: Clang computes the square roots and divisions of 4 pairs in one `ymm` register, which needs vectorization across iterations.

Run time before these changes, idle, minimum of 7 (seconds):

| Workload | Clang | GCC | Blood | upstream 0.5.3 | FTLC |
|---|---|---|---|---|---|
| nbody | **0.538** | 0.596 | 0.559 | 0.590 | 0.589 |
| trees | 1.251 | 0.819 | 0.278 | 0.352 | **0.271** |
| words | 0.724 | 0.692 | 0.302 | 0.372 | **0.289** |
| sort | 0.709 | 1.646 | 0.331 | **0.287** | 0.288 |
| sieve | 0.630 | 0.621 | 0.609 | **0.576** | 0.577 |
| large tables | 1.626 | 1.333 | | 0.483 | **0.452** |
| long keys | 2.040 | 2.134 | | 1.493 | **1.337** |
| virtual calls | 0.939 | 0.958 | | 0.818 | **0.817** |
| exceptions | 1.155 | 0.526 | | **0.066** | **0.066** |
| formatting | 0.580 | 0.633 | | **0.267** | **0.267** |
| pipeline | **0.759** | 0.891 | | 0.824 | 0.826 |

The library work (R1-R3, R6) lives in `modules/opt/` and is wired into the runtime prelude by a narrow hook. Output then differs from upstream's, so for those parts the byte-identity gate S1 becomes a run-time comparison, as the implementation plan provides.

## 8. Upstream changes

Upstream releases often and without release notes (0.5.0 to 0.5.3 within two days of 0.4.28: 193 files, +25k/-6k
lines of vectorizer, value numbering, preprocessor and lexer, constant evaluation, arm64). This repository has its own
layout and changes many of the same files.

1. A release is ported as a whole, with each conflict resolved by hand: its changes cross areas and do not build area
   by area. It is one commit.
2. The port is judged by the benchmark against `main`: it gains beyond noise somewhere and loses no case by more than 3%.
3. Do not take in: known or found bugs, reliance on declarations leaking across units, new global state across layers,
   headers where a module unit fits.
4. It passes the tests, the module cases, self-hosting and the output gates, whose baseline moves to the ported release.
5. Record what was taken, adapted and rejected, with the measured effect, in `.agents/docs/upstream-ports.md`.

## 9. Hardware

**No CPU feature is written into the sources.**

- `build.mcpp` chooses the target flags from the build's options: the release baseline (`haswell`, the default today, with its CPU check at start), or another `-march`, including `native` for a build used where it was built.
- One module turns the target's predefined macros into `constexpr` values (vector width, cache line, ...). Other code branches on them with `if constexpr`. Preprocessor conditionals stay only there and where a type or intrinsic exists on one target alone.
- What belongs to the machine that *runs* the compiler (core count, performance and efficiency cores, huge page support) is read at run time, never baked in.

| Feature | Use | Evidence needed |
|---|---|---|
| Vector units | lexing, hashing, comparisons, table probing (R1), sort partitioning | per routine, on the benchmark |
| Huge pages (`madvise`) | compiler arenas; the runtime's large allocations | TLB-bound phases: the `mcpp` link |
| Performance and efficiency cores | longest jobs first; threads for short parallel loops only when they pay (a 6 us loop takes 1 ms today) | `--time` |
| Code layout | profile-guided, function-ordered release build of the compiler | B6 |

**GPU.** Not planned. This machine has an RTX 4080, so the question was measured rather than assumed:

- Making a CUDA device usable takes 105-120 ms warm (250 ms cold, `cuInit` and a context); moving 1 MB to it and back takes 0.3 ms. FTLC compiles the five-kernel file in 14-20 ms in all, so a compiler process cannot start the device and gain. Only a resident server could pay that once.
- Even then, what could run on it is small: in FTLC's link of itself (2.3 s), lexing with preprocessing is 6%, and preprocessing follows macro state token by token.
- The two largest parts of compilation, preprocessing (macro state) and semantic analysis (lookup, templates, constant evaluation), are chains of dependencies, not data-parallel work. Optimization and code generation already run per function on all cores.
- A research compiler, [Pareas](https://github.com/Snektron/pareas), runs a whole pipeline on a GPU, for a small imperative language; nothing comparable exists for C++.
- Revisit if a resident server (M6) shows a large data-parallel phase, such as hashing thousands of files.

## 10. Layout and coupling

```
modules/
  cppiso/   C++ standard features (C++ Modules)      exists
  accel/    build speed: deferred and shared checks  exists
            cache/, resident/, batch/                new
  opt/      run speed: containers, allocator, this repository's passes   new
  sys/      exists
tests/bench/  the benchmark
```

- `src/` follows upstream's layout. This repository's work lives under `modules/`; `src/` gets narrow hooks (an interface, a callback, an include) that call into it.
- An exception needs a measured performance reason, written in the PR.
- CI reports the lines of `src/` that differ from the ported upstream release, so that coupling is visible.

## 11. Benchmark (`tests/bench/`)

`tests/bench/run.py` (M1) writes the report; the incremental matrix of `tests/bench/incremental.cpp` stays.

- **Programs.** K: kernels (the five above, plus large and string-keyed hash tables, virtual calls, formatting, a vectorizable pipeline, exceptions, template- and `constexpr`-heavy compiles). G: the generated project at 200 and 2000 modules, in headers, modules and Blood form. R: FTLC and `mcpp`.
- **Scenarios.** Clean release and debug; nothing changed; comment; body in an implementation unit; body in an interface unit; private signature; exported signature; new unit; new import; a second project directory that shares the build system's cache.
- **Measures.** Wall, CPU, peak memory, binary size, run time.
- **Method.** Compilers in turn, order rotated; single-threaded runs pinned to one performance core; only samples with at least 90% idle count, others are marked; an edit changes the generated code, and incremental samples follow one change and its reversal; 5 rounds or more; minimum and median; an A/A copy; outputs must be identical.
- **One command** writes the report. CI runs K and G-200 against upstream: it fails when a build fails or outputs differ, and reports the ratios.

## 12. Milestones

One PR per milestone, squashed into `main`.

| ID | Content | Depends on | Acceptance | Size |
|---|---|---|---|---|
| M1 | Benchmark and controlled baseline | | one command writes the report; A/A within 3%; outputs identical | S |
| M2 | Containers and allocator (R1-R3) | M1 | words and large tables at most 0.8x of Blood; trees at most Blood's; standard containers pass tests of reference stability, bucket interface and iterator rules | M |
| M3 | Port upstream 0.5.x | M1 | each port gains at least 3% somewhere and loses no case by more than 3% | M |
| M4 | Build flow (B1) and the `mcpp` side | M1 | modules through `mcpp` at most 1.2x one command; FTLC's self-build through `mcpp` at most upstream's one command | M, plus `mcpp` |
| M5 | Cache and early cutoff (B2) | M3 | a comment edit of `mcpp` that no line-dependent construct follows under 1 s | M |
| M6 | Resident front end and incremental back end (B3, B4), measurement first | M5 | one-unit edit of `mcpp` at most half of Clang's time; bytes equal to a clean build | L |
| M7 | Parallel front end, compiler's data layout and release build (B5, B6) | M3 | clean link of `mcpp` and FTLC at least 2x faster than today; peak memory halved | L |
| M8 | Vectorization and whole-program optimizations (R4-R6) | M3 | run target of section 1 on all of K | L |

## 13. Risks

- A faster container changes iteration order. The standard does not promise it, but programs that rely on it change behavior.
- The prototypes have no growth, erase or long keys; finished containers will be somewhat slower than section 4.
- Upstream moves fast (0.4.28 to 0.5.1 in a day). "Faster than upstream" has to be re-proven for every release.
- A resident front end holds gigabytes for large projects and must give the same bytes as a clean build.
- The development machine is often loaded; acceptance runs need idle windows or a dedicated runner.

## 14. Decisions

| ID | Question | State |
|---|---|---|
| D1 | What counts as "faster than all"? | Decided: parity is the floor; targets in section 1. |
| D2 | Large-project edits: resident front end, or per-unit code generation for development builds? | Decided: resident front end; it keeps cross-unit optimization. |
| D3 | Upstream: port by area with measurements, instead of merging? | Decided: yes. |
| D4 | May M4 change `mcpp` (whole-program toolchain capability)? | Decided: yes, developed in a local worktree of `mcpp`, reported through mcpp#1169. `mcpp` answered there (2026.12.29.1): not in the engine; one invocation per target belongs in a rule package, so M4 starts with that. |
| D5 | Keep per-unit checking at `-c` as the default under `mcpp`? | Decided: yes; `=fast` stays a choice. |
| D6 | May the output differ from upstream's for run-speed work? | Decided with D1: yes, with run-time gates. |
| D7 | Should the flat container (R2) become the default behind `std::unordered_map`? | Decided: no; it breaks programs that keep references. R1 already beats Blood in the prototype. |
