#!/usr/bin/env python3
# Apache License 2.0, see LICENSE-APACHE
# Copyright (c) 2026 mcpp-community

"""Compile-speed gates against upstream: this tree must not be slower than the upstream release it merged.

  perf.py gate --seed FTLC [--work DIR]     build both sides as releases are built, then measure and judge them
  perf.py build OUT --seed FTLC [--upstream | --pgo]
                                            build one side: stage1, the runtime memo, stage2 (OUT/mcxx, or OUT/ftlc).
                                            --pgo: stage2 uses the profile of its own compiles, as mcxx is released
  perf.py measure REF CAND [--slack N]      measure two release binaries; --slack raises the time limits by N
  perf.py build-time REF CAND --seed FTLC   only S6, for the two directories `build` wrote

FTLC is a compiler that compiles C++ modules. The upstream side is verify.py's BASELINE; both sides are built by the
same seed, neither with a profile: the gate compares the code. A copy of REF runs beside the two (the A/A control): a workload whose control strays more than 2% is
measured again and, if it still strays, reported as noisy. Exit status: 0 the gates hold, 1 one fails, 2 noise.
Run it on a machine that is otherwise as idle as it can be.
"""
import argparse
import concurrent.futures
import os
import pathlib
import shutil
import statistics
import subprocess
import sys
import tempfile
import time

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from verify import BASELINE, baseline_archive  # noqa: E402

ROOT = pathlib.Path(__file__).resolve().parent.parent


def physical_cores():
    """One for each core this process may use: what a release of this tree takes as its number of jobs."""
    cpus = os.sched_getaffinity(0)
    try:
        return len({pathlib.Path(f"/sys/devices/system/cpu/cpu{c}/topology/thread_siblings_list").read_text()
                    for c in cpus})
    except OSError:
        return len(cpus)


# Both sides run with the same number of jobs: upstream counts fewer cores than there are where cores differ in their
# threads, and more jobs take more memory.
ENV = dict(os.environ, FTLC_NOCACHE="1", FTLC_JOBS=str(physical_cores()))
WARN = "-Wall -Wextra -Wno-unused-parameter"


def sh(cmd, cwd, env=ENV):
    subprocess.run(["sh", "-c", cmd], cwd=cwd, env=env, check=True)


def baseline_tree(work: pathlib.Path) -> pathlib.Path:
    tree = work / f"upstream-{BASELINE}"
    if not (tree / "src").is_dir():
        tree.mkdir(parents=True, exist_ok=True)
        subprocess.run(["tar", "-x", "-C", str(tree)], input=baseline_archive(), check=True)
    return tree


class Side:
    """One source tree and how releases compile it: upstream as one unit, this tree as module units."""

    def __init__(self, tree: pathlib.Path, modules: bool):
        self.tree = tree
        self.src = "ftlc/src" if modules else "src"  # upstream's tree has its sources at the top
        native = "-fmodules -DFTL_ARCH_X64 -DFTL_OS_LINUX " if modules else ""  # upstream takes its target from config.h
        self.flags = f"-std=c++23 {native}-O3 {WARN}"
        self.lex = f"$(tools/sources.sh lex) {self.src}/tools/mkimage.cpp" if modules else "src/tools/mkimage.cpp"
        self.image_define = "-DFTLC_MKIMAGE" if modules else ""
        self.sources = "$(tools/sources.sh)" if modules else "src/unity.cpp"

    def compile(self, seed, gen, extra, out):
        sources = f"{self.sources} {gen}/runtime_embed.cpp {gen}/libimage_embed.cpp"
        sh(f"{seed} {self.flags} {extra} -I{self.src} -I{gen} {sources} -static -o {out}", self.tree)

    def release(self, seed, out: pathlib.Path, pgo: bool = False):
        """release.yml's steps; returns OUT/mcxx (OUT/ftlc for upstream)."""
        shutil.rmtree(out, ignore_errors=True)
        gen = out / "gen"
        (out / "rtmemo").mkdir(parents=True)
        gen.mkdir()
        sh(f"{seed} -std=c++23 -O3 {self.src}/tools/mkembed.cpp -o {out}/mkembed && {out}/mkembed {self.src} {gen} >/dev/null", self.tree)
        sh(f"{seed} {self.flags} {self.image_define} -I{self.src} -I{gen} {self.lex} -o {out}/mkimage && "
           f"{out}/mkimage {gen}/libimage.bin {gen}/libimage_embed.cpp >/dev/null", self.tree)
        self.compile(seed, gen, "", out / "stage1")
        for n, (f, o) in enumerate(((f, o) for f in train(self.tree, self.src) for o in ("-O0", "-O3")), 1):
            record = out / "rtmemo" / str(n)
            record.mkdir()
            subprocess.run([str(out / "stage1"), o, str(f), "-o", "/dev/null"], cwd=out / "rtmemo", check=True,
                           env=dict(ENV, FTLC_RTMEMO_RECORD=str(record)))
        sh(f"{out}/mkembed --rtmemo {out}/rtmemo {gen} >/dev/null", self.tree)
        digest = subprocess.run(["sha256sum", str(gen / "rtmemo.inc")], check=True, capture_output=True, text=True)
        binary = out / ("mcxx" if (self.tree / "modules").is_dir() else "ftlc")  # upstream keeps its name
        memo = f"-DFTLC_RTMEMO_IMAGE={digest.stdout[:64]}"
        if pgo:
            memo += f" -fprofile-use={self.profile(out, gen, memo)}"
        self.compile(out / "stage1", gen, memo, binary)
        return binary

    def profile(self, out: pathlib.Path, gen, memo) -> pathlib.Path:
        """The counts of an instrumented compiler compiling the training programs and itself; returns their file."""
        record = out / "profile"
        record.mkdir()
        counts, instrumented = record / "counts", record / "instrumented"
        self.compile(out / "stage1", gen, f"{memo} -fprofile-generate={counts}", instrumented)
        # The same counts, hence the same release, on each run: one job, and the same addresses.
        fixed = ["setarch", os.uname().machine, "-R", str(instrumented)]
        env = dict(ENV, FTLC_JOBS="1", FTLC_PROFILE=str(counts))
        for f, o in ((f, o) for f in train(self.tree, self.src) for o in ("-O0", "-O3")):
            subprocess.run([*fixed, o, str(f), "-o", "/dev/null"], cwd=record, env=env, check=True,
                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        for o in ("-O0", "-O3"):
            sh(f"{' '.join(fixed)} {self.flags} {o} -w -I{self.src} -I{gen} {self.sources} {gen}/runtime_embed.cpp "
               f"{gen}/libimage_embed.cpp -static -o {record}/self", self.tree, env)
        return counts


def train(tree: pathlib.Path, src: str = "src"):
    return sorted([*(tree / src / "tools/train").glob("*.c"), *(tree / src / "tools/train").glob("*.cpp")])


def upstream_side(work):
    return Side(baseline_tree(work), False)


def candidate_side():
    return Side(ROOT, True)


HEAVY = "algorithm chrono filesystem format functional iostream map memory optional ranges regex set string thread " \
        "unordered_map variant vector".split()
PROGRAMS = {
    "h.c": '#include <stdio.h>\nint main(void) { puts("hi"); return 0; }\n',
    "h.cpp": '#include <iostream>\nint main() { std::cout << "hi\\n"; }\n',
    "heavy.cpp": "".join(f"#include <{h}>\n" for h in HEAVY) + "int main() { std::map<std::string, std::vector<int>> m; "
                 'm["a"].push_back(1); std::cout << std::format("{}\\n", m.size()); }\n',
    "std.cpp": 'import std;\nint main() { std::map<std::string, std::vector<int>> m; m["a"].push_back(1); '
               'std::println("{}", m.size()); }\n',
}


class Bench:
    def __init__(self, ref, cand, work: pathlib.Path, runs: int, slack: float):
        self.work, self.runs, self.slack = work, runs, slack
        control = work / "control"
        shutil.copy(ref, control)
        self.bins = [("ref", str(ref)), ("control", str(control)), ("cand", str(cand))]
        for name, text in PROGRAMS.items():
            (work / name).write_text(text)

    def one(self, binary, args, out):
        """Compile once and return the peak memory in MB."""
        r = subprocess.run(["/usr/bin/time", "-f", "%M", binary, *args, "-o", str(self.work / out)], env=ENV,
                           cwd=self.work, capture_output=True, text=True)
        if r.returncode:
            sys.exit(f"{binary} {' '.join(args)} failed:\n{r.stderr[-2000:]}")
        return int(r.stderr.split()[-1]) // 1024

    def sample(self, fn):
        times = {n: [] for n, _ in self.bins}
        memory = {n: [] for n, _ in self.bins}
        for i in range(self.runs):
            for name, binary in self.bins[i % 3:] + self.bins[:i % 3]:  # rotated, so that drift hits all
                start = time.monotonic()
                memory[name].append(fn(name, binary))
                times[name].append(time.monotonic() - start)
        # The median: a peak varies by some percent from run to run, and the largest of a set of runs most of all.
        return times, {n: statistics.median(v) for n, v in memory.items()}

    def judge(self, label, fn, limit):
        limit += self.slack
        for attempt in (1, 2):
            times, memory = self.sample(fn)
            low = {n: min(v) for n, v in times.items()}
            median = {n: statistics.median(v) for n, v in times.items()}
            control, ratio = low["control"] / low["ref"], low["cand"] / low["ref"]
            if abs(control - 1) <= 0.02 or attempt == 2:
                break
        mem_ratio = memory["cand"] / memory["ref"] if memory["ref"] else 1
        noisy = abs(control - 1) > 0.02
        slow = ratio > limit
        fat = memory["ref"] > 100 and mem_ratio > 1.02
        verdict = "FAIL" if slow and not noisy else "noisy" if noisy and slow else "ok"
        if fat:
            verdict = "FAIL memory"
        print(f"{label:28s} ref {low['ref']:7.3f}s  cand/ref min {ratio:.3f} median {median['cand'] / median['ref']:.3f}"
              f"  A/A {control:.3f}  memory {memory['ref']:.0f} -> {memory['cand']:.0f} MB  limit {limit:.2f}  {verdict}",
              flush=True)
        return verdict


def measure(ref, cand, tree: pathlib.Path, gen: pathlib.Path, work: pathlib.Path, runs: int, slack: float = 0.0):
    bench = Bench(ref, cand, work, runs, slack)
    unity = ["-std=c++23", f"-I{tree}/src", f"-I{gen}", str(tree / "src/unity.cpp")]
    cxx = ["-std=c++23"]

    def repeat(args, times):
        def fn(name, binary):
            return max(bench.one(binary, args, f"{name}.out") for _ in range(times))
        return fn

    def corpus(name, binary):
        for f in train(tree):
            for o in ("-O0", "-O3"):
                bench.one(binary, [o, str(f)], f"{name}.out")
        return 0

    def parallel(name, binary):
        with concurrent.futures.ThreadPoolExecutor(32) as pool:
            for _ in range(4):
                list(pool.map(lambda k: bench.one(binary, [*cxx, "-c", "heavy.cpp"], f"{name}{k}.o"), range(32)))
        return 0

    verdicts = []
    # S2: whole compiles; short ones are repeated until a sample takes about half a second.
    for label, args, times in (("hello.c -O0", ["-O0", "h.c"], 150), ("hello.c -O3", ["-O3", "h.c"], 150),
                               ("hello.cpp -O0", ["-O0", "h.cpp"], 80), ("hello.cpp -O3", ["-O3", "h.cpp"], 80),
                               ("standard headers -O0", [*cxx, "-O0", "heavy.cpp"], 32),
                               ("import std -O0", [*cxx, "-O0", "std.cpp"], 32),
                               ("unity.cpp -O3", ["-O3", *unity], 1)):
        verdicts.append(bench.judge(label, repeat(args, times), 1.02))
    verdicts.append(bench.judge("train corpus", corpus, 1.02))
    # S3: the front end alone.
    for label, args, times in (("standard headers -c", [*cxx, "-c", "heavy.cpp"], 40),
                               ("unity.cpp -c", ["-c", *unity], 1),
                               ("unity.cpp -fsyntax-only", ["-fsyntax-only", *unity], 1),
                               ("unity.cpp -E", ["-E", *unity], 3)):
        verdicts.append(bench.judge(label, repeat(args, times), 1.02))
    # S4: many front ends at once.
    verdicts.append(bench.judge("4 x 32 concurrent -c", parallel, 1.00))
    # S7
    size = os.path.getsize(cand) / os.path.getsize(ref)
    print(f"{'binary size':28s} cand/ref {size:.3f}  limit 1.05  {'ok' if size <= 1.05 else 'FAIL'}")
    verdicts.append("ok" if size <= 1.05 else "FAIL")
    return verdicts


def build_time(sides, seed, gens, work, runs, slack=0.0):
    """S6: one command building each tree, by one seed."""
    times = {name: [] for name in sides}
    for _ in range(runs):
        for name, side in sides.items():
            start = time.monotonic()
            side.compile(seed, gens[name], "-w", work / "built")
            times[name].append(time.monotonic() - start)
    ratio, limit = min(times["cand"]) / min(times["ref"]), 1.05 + slack
    verdict = "ok" if ratio <= limit else "FAIL"
    print(f"{'building the compiler':28s} ref {min(times['ref']):7.3f}s  cand/ref min {ratio:.3f}  limit {limit:.2f}  "
          f"{verdict}")
    return verdict


def status(verdicts):
    if any(v.startswith("FAIL") for v in verdicts):
        return 1
    return 2 if "noisy" in verdicts else 0


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = parser.add_subparsers(dest="command", required=True)
    gate = sub.add_parser("gate")
    gate.add_argument("--seed", required=True)
    gate.add_argument("--work", help="keep the builds here (default: a temporary directory)")
    gate.add_argument("--runs", type=int, default=9)
    one = sub.add_parser("build")
    one.add_argument("out")
    one.add_argument("--seed", required=True)
    kind = one.add_mutually_exclusive_group()
    kind.add_argument("--upstream", action="store_true")
    kind.add_argument("--pgo", action="store_true")
    two = sub.add_parser("measure")
    two.add_argument("ref")
    two.add_argument("cand")
    two.add_argument("--runs", type=int, default=9)
    two.add_argument("--slack", type=float, default=0.0, help="for shared machines, where 2%% is below the noise")
    three = sub.add_parser("build-time")
    three.add_argument("ref", help="what `build --upstream` wrote")
    three.add_argument("cand", help="what `build` wrote")
    three.add_argument("--seed", required=True)
    three.add_argument("--runs", type=int, default=9)
    three.add_argument("--slack", type=float, default=0.0)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="ftlc-perf.") as tmp:
        scratch = pathlib.Path(tmp)
        if args.command == "build":
            side = upstream_side(scratch) if args.upstream else candidate_side()
            print(side.release(pathlib.Path(args.seed).resolve(), pathlib.Path(args.out).resolve(), args.pgo))
            return 0
        if args.command == "measure":
            tree = baseline_tree(scratch)
            gen, cand = scratch / "gen", pathlib.Path(args.cand).resolve()
            gen.mkdir()
            sh(f"{cand} -std=c++23 -O3 src/tools/mkembed.cpp -o {scratch}/mkembed && {scratch}/mkembed src {gen} >/dev/null && "
               f"{cand} -std=c++23 -O3 -Isrc -I{gen} src/tools/mkimage.cpp -o {scratch}/mkimage && "
               f"{scratch}/mkimage {gen}/libimage.bin {gen}/libimage_embed.cpp >/dev/null", tree)
            return status(measure(pathlib.Path(args.ref).resolve(), cand, tree, gen, scratch, args.runs, args.slack))
        if args.command == "build-time":
            sides = {"ref": upstream_side(scratch), "cand": candidate_side()}
            gens = {"ref": pathlib.Path(args.ref).resolve() / "gen", "cand": pathlib.Path(args.cand).resolve() / "gen"}
            seed = pathlib.Path(args.seed).resolve()
            return status([build_time(sides, seed, gens, scratch, args.runs, args.slack)])
        work = pathlib.Path(args.work).resolve() if args.work else scratch / "builds"
        work.mkdir(parents=True, exist_ok=True)
        seed = pathlib.Path(args.seed).resolve()
        sides = {"ref": upstream_side(work), "cand": candidate_side()}
        bins = {name: side.release(seed, work / name) for name, side in sides.items()}
        print(f"upstream {BASELINE} against this tree, load {os.getloadavg()[0]:.1f}")
        verdicts = measure(bins["ref"], bins["cand"], sides["ref"].tree, work / "ref/gen", scratch, args.runs)
        gens = {name: work / name / "gen" for name in sides}
        verdicts.append(build_time(sides, bins["cand"], gens, scratch, max(5, args.runs // 2)))
        return status(verdicts)


if __name__ == "__main__":
    sys.exit(main())
