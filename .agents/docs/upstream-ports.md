# Upstream ports

Upstream is `rysana-os/ftlc`. This tree started at its 0.4.28 (`1786465`). Each port is recorded here: what was taken,
what was adapted to this tree's layout, what was left out, and the measured effect.

## 0.5.3 (`48c7655`)

Taken: everything from 0.4.28 to 0.5.3 (193 files, about 25k lines added and 6k removed): the loop vectorizer passes,
value tables, state threading, preprocessor and lexer speedups, the parser state structs, arm64 additions, the
container conformance fixes, three plugins.

One commit, not one per area as the performance design planned: the changes cross areas (the representation of
template arguments, the saved parser state, the pass pipeline) and do not build area by area.

Adapted to this tree:

- New passes are module units (`state_threads`, `value_tables`, `vectorize_lanes`, `vectorize_permute`,
  `loopcarry`); `neon_vops` and `lane_shuffle` are partitions of `ftlc.ir`.
- The container changes are applied to the cache-line table in `modules/opt/containers`.
- System macros come from `ftlc.sys` and `ftlc.base:limits`; `ftlc.sys:simd` gained the intrinsics upstream started
  to use.
- The template `Parser::declare_all` moved to the parser's partition, as several units instantiate it.
- The path that checks modules at link time passes the new scan results to the ISA helpers.

Kept from this tree where upstream differs:

- The main unit is the last one (imported modules come first), where upstream takes the first.
- The vectorizer names its intermediate values, so that the order of instructions does not depend on the order the
  host compiler evaluates arguments in.
- Huge pages are withheld when free memory is fragmented (`SmallPages` follows that).

Left out:

- `src/unity.cpp`: this tree builds modules. Its `static_assert` on the library image's layout is covered by the
  hash that loading the image checks.

Measured against `main` before the port (i9-13900K; compile times are minima with both sides taking turns, on the same
inputs; memory is the median peak):

| Compile | `main` | ported | upstream 0.5.3 |
|---|---|---|---|
| FTLC 0.4.28 in one file, `-c` | 965 ms, 853 MB | 779 ms, 681 MB | 768 ms, 672 MB |
| the same, `-O3` | 1895 ms, 1765 MB | 1562 ms, 1521 MB | 1540 ms, 1523 MB |
| the same, `-fsyntax-only` | 943 ms, 857 MB | 758 ms, 682 MB | 748 ms, 675 MB |
| the same, `-E` | 282 ms | 270 ms | 269 ms |
| standard headers, `-c` | 11.6 ms, 53 MB | 10.1 ms, 32 MB | 9.7 ms, 32 MB |
| standard headers, `-O0` | 14.2 ms | 12.8 ms | 13.1 ms |
| `import std`, `-O0` | 15.7 ms | 15.5 ms | 15.2 ms |
| hello world in C, `-O0` | 2.83 ms | 2.61 ms | 2.35 ms |

Run time of the kernels in `tests/bench/kernels` is within 3% of `main` everywhere (one performance core, minimum of 9,
21 for the two nearest the limit).

A hello world still starts about 0.25 ms slower than with upstream's build, as it did before the port: this tree's
module build has about 320 KB more code and touches a few more pages. Layout of the release build (milestone M7) is
where to remove it.
