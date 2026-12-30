# FTLC benchmark baseline

Date: 2026-12-29. The numbers the performance stage starts from, measured with `tests/bench/run.py` (see `docs/build.md`).

i9-13900K, restricted to its performance cores (CPUs 0-15), Linux 6.8. Clang 23.1.6 (libc++), GCC 16.1.0, Blood 0.0.25, mcpp 2026.12.27.3. "FTLC" is this repository's main branch; "upstream" is FTLC 0.4.28 as imported. 5 rounds. Every value is the minimum, in seconds, of the samples taken with the machine at least 90% idle (36 of 996 samples were rejected). All 130 output comparisons agreed.

FTLC was also run as a second, identical copy (A/A). 32 of 38 cells agreed within 3% or 5 ms; the worst was `sort` at 21%, so differences of that size in `sort` mean nothing.

## Programs built

| Workload | Blood | Clang | FTLC | GCC | Upstream | FTLC / best other |
|---|---|---|---|---|---|---|
| nbody | 0.559 | **0.537** | 0.589 | 0.596 | 0.589 | 1.10 |
| trees | **0.283** | 1.266 | 0.351 | 0.817 | 0.352 | 1.24 |
| words | **0.298** | 0.719 | 0.368 | 0.687 | 0.364 | 1.23 |
| sort | 0.339 | 0.718 | 0.411 | 1.648 | **0.311** | 1.32 (noisy) |
| sieve | 0.609 | 0.679 | 0.613 | 0.648 | **0.593** | 1.03 |
| tables, large | | 1.617 | 0.513 | 1.329 | **0.507** | 1.01 |
| tables, long | | 2.037 | 1.430 | 2.120 | **1.415** | 1.01 |
| objects, dispatch | | 0.947 | **0.861** | 0.976 | 0.920 | 0.94 |
| objects, exceptions | | 1.159 | 0.062 | 0.527 | **0.062** | 1.00 |
| streams, format | | 0.578 | 0.265 | 0.633 | **0.265** | 1.00 |
| streams, pipeline | | **0.782** | 0.856 | 0.884 | 0.835 | 1.09 |

## Compiling one file

| Program | Blood | Clang | FTLC | GCC | Upstream |
|---|---|---|---|---|---|
| five kernels | 0.850 | 0.487 | 0.015 | 1.315 | 0.014 |
| objects | | 0.207 | 0.010 | 0.344 | 0.010 |
| streams | | 0.731 | 0.012 | 1.948 | 0.012 |
| tables | | 0.309 | 0.015 | 0.512 | 0.014 |
| templates | | 1.839 | 0.193 | 3.949 | 0.191 |
| five kernels, after one edit | 0.557 | 0.496 | 0.014 | 1.315 | 0.014 |

One file is at parity with upstream and 9 to 160 times faster than the others.

## A project of 200 modules

"Headers" is one header and one source file per module, compiled in parallel by one process each and linked; "modules" is the same program as C++ Modules built by mcpp.

| Scenario | Blood | Clang, headers | Clang, modules | FTLC, headers | FTLC, modules | GCC, headers | GCC, modules | Upstream, headers |
|---|---|---|---|---|---|---|---|---|
| clean | 6.80 | 7.49 | 4.66 | **0.370** | 1.405 | (1) | 14.64 | 0.486 |
| comment | 4.98 | 0.338 | 0.318 | 0.178 | 0.297 | 0.641 | 0.607 | **0.172** |
| function body | 5.22 | 0.348 | 0.357 | **0.175** | 0.299 | 0.644 | 0.749 | 0.175 |
| body in an interface | 5.01 | 0.342 | 0.724 | **0.173** | 0.300 | 0.643 | 1.779 | 0.173 |
| private signature | 5.51 | 0.340 | 0.354 | **0.172** | 0.300 | 0.656 | 0.747 | 0.174 |
| exported signature | 5.58 | 0.345 | 0.717 | 0.175 | 0.342 | 0.659 | 1.784 | **0.174** |
| new unit | 5.55 | **0.043** | 0.723 | 0.171 | 0.341 | 0.100 | 1.741 | 0.170 |
| new import | 5.50 | 0.341 | 0.362 | 0.174 | 0.301 | 0.649 | 0.745 | **0.173** |
| unchanged | 5.03 | | 0.126 | | **0.061** | | 0.127 | |
| second directory, shared cache | | | 4.66 | | **1.409** | | 14.65 | |

(1) Not measured: one sample failed while the compiler read a toolchain header. The header on disk is intact.

FTLC's module build is the fastest module build, but it takes 1.7 to 2 times as long as FTLC's own header build after an edit, and 3.8 times as long from clean.

## What is behind, and where it is handled

| Gap | Cause | Milestone |
|---|---|---|
| words 1.23x Blood | chained hash table: a lookup follows pointers through a list | M2 |
| trees 1.24x Blood | recursive `unique_ptr` destruction: move assignment is not inlined, and null children are called | M2 |
| nbody 1.10x Clang | Clang unrolls the pair loop and vectorizes it; FTLC keeps it scalar | M8 |
| pipeline 1.09x Clang | not yet examined | M8 |
| module build against header build | one process per unit, each loading the built-in library again; mcpp's scan and planning | M4 to M6 |
| new unit against Clang | the link redoes the whole program | M5 |

## Not yet measured

The `real` suite (building mcpp and FTLC themselves) is missing: other builds occupied the machine and its samples were rejected. It will be added with the next measurement.
