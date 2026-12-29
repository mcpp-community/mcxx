#!/usr/bin/env python3
# Apache License 2.0, see LICENSE-APACHE
# Copyright (c) 2026 mcpp-community

"""Differential and speed checks for behaviour-preserving changes to FTLC.

  verify.py reference OUT            build the frozen baseline compiler into OUT/ftlc
  verify.py compare REF CAND         both compilers must emit byte-identical programs; a case listed in
                                     verify-differs.txt may emit other bytes if they behave the same
  verify.py timing REF CAND          CAND must not compile slower than REF

The baseline is the unity build of BASELINE. Compare compilers built by the same
host compiler: output can depend on it (an LLVM-built ftlc differs on one case).
"""
import argparse
import concurrent.futures as futures
import os
import pathlib
import shutil
import statistics
import subprocess
import sys
import tempfile
import time

# FTLC 0.5.3, the upstream release this tree is based on. Its history is not part of this repository.
BASELINE = "48c7655ab593d9dcc4db158b709341d89e688f54"
UPSTREAM = "https://github.com/rysana-os/ftlc"
ROOT = pathlib.Path(__file__).resolve().parent.parent
DIFFERS = ROOT / "tools/verify-differs.txt"
FLAGS = ["-std=c++23", "-O3", "-Wall", "-Wextra", "-Wno-unused-parameter"]
ENV = dict(os.environ, FTLC_NOCACHE="1")


def run(cmd, **kw):
    print("+", " ".join(map(str, cmd)), flush=True)
    subprocess.run([str(c) for c in cmd], check=True, env=ENV, **kw)


def baseline_archive() -> bytes:
    """The sources of BASELINE as a tar, fetched from upstream the first time."""
    git = ["git", "-C", str(ROOT)]
    if subprocess.run([*git, "cat-file", "-e", f"{BASELINE}^{{commit}}"], capture_output=True).returncode:
        subprocess.run([*git, "fetch", "--quiet", "--depth=1", "--no-tags", UPSTREAM, BASELINE], check=True)
    return subprocess.run([*git, "archive", BASELINE, "src"], check=True, capture_output=True).stdout


def baseline_tree(work: pathlib.Path) -> pathlib.Path:
    """The sources of BASELINE, extracted once into work/baseline."""
    tree = work / "baseline"
    if not (tree / "src").is_dir():
        tree.mkdir(parents=True, exist_ok=True)
        subprocess.run(["tar", "-x", "-C", str(tree)], input=baseline_archive(), check=True)
    return tree


def reference(args):
    out = pathlib.Path(args.out).resolve()
    out.mkdir(parents=True, exist_ok=True)
    src = baseline_tree(out) / "src"
    gen = out / "gen"
    cxx = os.environ.get("CXX") or shutil.which("x86_64-linux-musl-g++") or "g++"
    run([cxx, "-std=c++23", "-O2", "-static", src / "tools/mkembed.cpp", "-o", out / "mkembed"])
    run([out / "mkembed", src, gen])
    run([cxx, "-std=c++23", "-O1", "-static", f"-I{src}", f"-I{gen}", src / "tools/mkimage.cpp", "-o", out / "mkimage"])
    # mkimage reads the sources it was built from, relative to where it runs
    run([out / "mkimage", gen / "libimage.bin", gen / "libimage_embed.cpp"], cwd=src.parent)
    unity = [f"-I{src}", f"-I{gen}", src / "unity.cpp", "-static"]
    run([cxx, "-std=c++23", "-O0", "-w", *unity, "-o", out / "stage0"])
    run([out / "stage0", *FLAGS, *unity, "-o", out / "ftlc"])


def corpus(work: pathlib.Path):
    """(name, arguments) of every program both compilers build."""
    src = baseline_tree(work) / "src"
    train = sorted([*(src / "tools/train").glob("*.c"), *(src / "tools/train").glob("*.cpp")])
    for f in train:
        for opt in ("-O0", "-O3"):
            yield f"{f.name}{opt}", [opt, str(f)]


def self_compile(work: pathlib.Path, gen: pathlib.Path):
    src = baseline_tree(work) / "src"
    return ["-std=c++23", "-O3", f"-I{src}", f"-I{gen}", str(src / "unity.cpp"), "-static"]


def baseline_gen(work: pathlib.Path, compiler: str) -> pathlib.Path:
    """Generated sources of the baseline, built by the compiler under test."""
    gen = work / "gen"
    if not (gen / "libimage_embed.cpp").is_file():
        src = baseline_tree(work) / "src"
        run([compiler, "-std=c++23", "-O2", src / "tools/mkembed.cpp", "-o", work / "mkembed"])
        run([work / "mkembed", src, gen])
        run([compiler, "-std=c++23", "-O2", f"-I{src}", f"-I{gen}", src / "tools/mkimage.cpp", "-o", work / "mkimage"])
        run([work / "mkimage", gen / "libimage.bin", gen / "libimage_embed.cpp"], cwd=src.parent)
    return gen


def compile_one(compiler, args, out):
    p = subprocess.run([compiler, *args, "-o", str(out)], env=ENV, capture_output=True)
    return p.returncode, (out.read_bytes() if p.returncode == 0 else p.stderr)


def may_differ():
    lines = (line.split("#")[0].strip() for line in DIFFERS.read_text().splitlines())
    return {line for line in lines if line}


def behaves_alike(name, ref, cand, cases, work):
    """Whether two programs, or two builds of the baseline compiler, behave the same."""
    if name == "ftlc-self-compile":
        for i, (case, argv) in enumerate(cases):
            a, b = (compile_one(c, argv, work / f"self-{i}.{side}") for c, side in ((ref, "ref"), (cand, "cand")))
            if a != b:
                return False
        return True
    # Some programs print argv[0], so both sides get the same one.
    runs = [subprocess.run(["program"], executable=str(exe), cwd=work, env=ENV, capture_output=True, timeout=120,
                           stdin=subprocess.DEVNULL)
            for exe in (ref, cand)]
    return (runs[0].returncode, runs[0].stdout) == (runs[1].returncode, runs[1].stdout)


def compare(args):
    ref, cand = (str(pathlib.Path(p).resolve()) for p in (args.ref, args.cand))
    with tempfile.TemporaryDirectory(prefix="ftlc-verify.") as tmp:
        work = pathlib.Path(tmp)
        cases = list(corpus(work))
        if not args.no_self:
            cases.append(("ftlc-self-compile", self_compile(work, baseline_gen(work, ref))))

        def check(i_case):
            i, (name, argv) = i_case
            a = compile_one(ref, argv, work / f"{i}.ref")
            b = compile_one(cand, argv, work / f"{i}.cand")
            return name, a[0] == 0, a == b

        with futures.ThreadPoolExecutor(max_workers=args.jobs) as pool:
            results = list(pool.map(check, enumerate(cases)))
        broken = [n for n, ok, _ in results if not ok]
        differ, alike = [], []
        expected = may_differ()
        train = [c for c in cases if c[0] != "ftlc-self-compile"]
        for i, (name, ok, same) in enumerate(results):
            if same:
                continue
            base = name.rsplit("-O", 1)[0]
            if ok and base in expected and behaves_alike(name, work / f"{i}.ref", work / f"{i}.cand", train, work):
                alike.append(name)
            else:
                differ.append(name)
    print(f"compare: {len(results) - len(differ) - len(alike)}/{len(results)} identical")
    for n in broken:
        print("  reference failed to compile:", n)
    for n in alike:
        print("  other bytes, same behaviour:", n)
    for n in differ:
        print("  differs:", n)
    return 1 if differ or broken else 0


def timing(args):
    ref, cand = (str(pathlib.Path(p).resolve()) for p in (args.ref, args.cand))
    with tempfile.TemporaryDirectory(prefix="ftlc-timing.") as tmp:
        work = pathlib.Path(tmp)
        argv = self_compile(work, baseline_gen(work, ref))
        times = {ref: [], cand: []}
        for _ in range(args.runs):
            for c in (ref, cand):  # alternate, so that drift hits both
                start = time.monotonic()
                run_ok = subprocess.run([c, *argv, "-o", str(work / "a.out")], env=ENV)
                times[c].append(time.monotonic() - start)
                if run_ok.returncode:
                    return run_ok.returncode
    a, b = statistics.median(times[ref]), statistics.median(times[cand])
    print(f"timing: reference {a:.3f}s, candidate {b:.3f}s, ratio {b / a:.3f} (limit {args.limit})")
    return 0 if b <= a * args.limit else 1


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = p.add_subparsers(required=True)
    r = sub.add_parser("reference")
    r.add_argument("out")
    r.set_defaults(fn=reference)
    c = sub.add_parser("compare")
    c.add_argument("ref")
    c.add_argument("cand")
    c.add_argument("--jobs", type=int, default=4)
    c.add_argument("--no-self", action="store_true", help="skip compiling the baseline compiler itself")
    c.set_defaults(fn=compare)
    t = sub.add_parser("timing")
    t.add_argument("ref")
    t.add_argument("cand")
    t.add_argument("--runs", type=int, default=5)
    t.add_argument("--limit", type=float, default=1.05)
    t.set_defaults(fn=timing)
    args = p.parse_args()
    sys.exit(args.fn(args) or 0)


if __name__ == "__main__":
    main()
