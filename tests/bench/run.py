#!/usr/bin/env python3
# Apache License 2.0, see LICENSE-APACHE
# Copyright (c) 2026 mcpp-community

"""Builds the benchmark programs with every configured compiler, times the builds and the programs, checks that all of
them print the same, and writes a report.

  run.py --config CONFIG.json [--suites kernels,single,project,real] [--rounds 5] [--out DIR]

CONFIG names the compilers on this machine (see config.example.json). The compilers take turns, in an order that
rotates with each round; programs run pinned to one core; a sample counts if its CPUs were at least 90% idle just
before it (the harness waits up to idle_patience seconds, 30 by default, for that). "cpus" in CONFIG (such as "0-15")
keeps the whole benchmark on those CPUs, so that other work can use the rest of the machine. The candidate takes part
twice (A/A): the difference between its two columns is the noise of the run.
Exit status: 1 when a build failed or two programs printed different things, else 0.
"""
import argparse
import concurrent.futures
import json
import os
import pathlib
import platform
import shutil
import statistics
import subprocess
import sys
import tempfile
import time

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parent.parent
sys.path.insert(0, str(HERE))
import gen  # noqa: E402

FLAGS = ["-std=c++23", "-march=x86-64-v3", "-ffp-contract=off"]
# Source, argument, size, and whether its run is long enough to be timed.
KERNELS = [("five", "nbody", 20_000_000, True), ("five", "trees", 18, True), ("five", "words", 20_000_000, True),
           ("five", "sort", 30_000_000, True), ("five", "sieve", 100_000_000, True),
           ("tables", "large", 4_000_000, True), ("tables", "long", 1_000_000, True),
           ("objects", "dispatch", 1500, True), ("objects", "except", 50_000_000, True),
           ("streams", "format", 4_000_000, True), ("streams", "pipeline", 1500, True),
           ("templates", "run", 200, False)]
IDLE = 0.90
AA = " (A/A)"


class Failed(Exception):
    pass


def cpu_set(text):
    """The CPUs of a list such as "0-7,16"."""
    cpus = set()
    for part in text.split(","):
        first, _, last = part.partition("-")
        cpus.update(range(int(first), int(last or first) + 1))
    return cpus


def idle_share(window=0.25):
    """The share of time the CPUs this process may use were idle."""
    cpus = {f"cpu{n}" for n in os.sched_getaffinity(0)}

    def cpu():
        rows = [line.split() for line in open("/proc/stat")]
        fields = [[int(x) for x in row[1:9]] for row in rows if row[0] in cpus]
        return sum(map(sum, fields)), sum(f[3] + f[4] for f in fields)

    total0, idle0 = cpu()
    time.sleep(window)
    total1, idle1 = cpu()
    return (idle1 - idle0) / max(total1 - total0, 1)


def spawn(command, cwd, env):
    """Runs a command; returns its CPU seconds, its peak memory in MB and what it printed."""
    with tempfile.TemporaryFile() as out, tempfile.TemporaryFile() as err:
        p = subprocess.Popen(command, cwd=cwd, env=env, stdout=out, stderr=err)
        _, status, usage = os.wait4(p.pid, 0)
        p.returncode = os.waitstatus_to_exitcode(status)
        out.seek(0)
        err.seek(0)
        if p.returncode:
            raise Failed(f"{' '.join(map(str, command))}: exit {p.returncode}\n"
                         f"{(out.read() + err.read()).decode(errors='replace')[-2000:]}")
        return usage.ru_utime + usage.ru_stime, usage.ru_maxrss / 1024, out.read().decode(errors="replace")


def wait_idle(patience):
    """Waits for the machine to be idle, for at most `patience` seconds; the share that was idle last."""
    deadline = time.monotonic() + patience
    while (idle := idle_share()) < IDLE and time.monotonic() < deadline:
        time.sleep(1)
    return idle


def timed(action, patience):
    """Measures action(), which returns (CPU seconds, peak MB, printed)."""
    idle = wait_idle(patience)
    start = time.monotonic()
    cpu, mb, printed = action()
    return {"wall": time.monotonic() - start, "cpu": cpu, "mb": mb, "idle": idle}, printed


class Headers:
    """A project of headers and sources, built as make or ninja would: in parallel, each source whose text or included
    project headers changed, then a link if any was compiled."""

    def __init__(self, compiler, root, objects, jobs, env):
        self.compiler, self.root, self.objects, self.jobs, self.env = compiler, root, objects, jobs, env
        self.built = {}

    def signature(self, source):
        text = source.read_text()
        for line in text.splitlines():
            if line.startswith('#include "'):
                text += (self.root / line.split('"')[1]).read_text()
        return hash(text)

    def build(self, exe):
        cxx, flags, link = self.compiler["cxx"], FLAGS + ["-O3"] + self.compiler["flags"], self.compiler["link"]
        sources = sorted(self.root.glob("*.cpp"))
        signatures = {s: self.signature(s) for s in sources}
        stale = [s for s in sources if self.built.get(s) != signatures[s]]
        self.objects.mkdir(exist_ok=True)

        def compile_one(source):
            return spawn([cxx, *flags, "-c", str(source), "-o", str(self.objects / (source.stem + ".o"))], self.root,
                         self.env)

        with concurrent.futures.ThreadPoolExecutor(self.jobs) as pool:
            done = list(pool.map(compile_one, stale))
        for gone in set(self.built) - set(sources):
            (self.objects / (gone.stem + ".o")).unlink(missing_ok=True)
        if stale or set(self.built) != set(sources):
            objects = [str(self.objects / (s.stem + ".o")) for s in sources]
            done.append(spawn([cxx, *flags, *objects, *link, "-o", str(exe)], self.root, self.env))
        self.built = signatures
        return sum(d[0] for d in done), max((d[1] for d in done), default=0), ""


class Run:
    def __init__(self, config, rounds, out):
        self.config, self.rounds, self.out = config, rounds, out
        self.work = pathlib.Path(tempfile.mkdtemp(prefix="ftlc-bench."))
        if "cpus" in config:
            os.sched_setaffinity(0, cpu_set(config["cpus"]))
        self.jobs = config.get("jobs") or len(os.sched_getaffinity(0))
        self.cpu = str(config.get("run_cpu", 2))
        self.patience = config.get("idle_patience", 30)
        self.results, self.outputs, self.failures, self.versions = {}, {}, {}, {}
        self.round = 0
        self.candidate = config["candidate"]
        self.cxx = {name: dict(cxx=c["cxx"], flags=c.get("flags", []), link=c.get("link", []))
                    for name, c in config["compilers"].items()}
        self.cxx[self.candidate + AA] = self.cxx[self.candidate]
        drop = [k for k in os.environ if k.startswith("FTLC_") or k == "MCPP_TOOLCHAIN"]
        self.env = {k: v for k, v in os.environ.items() if k not in drop}
        # FTLC keeps what it linked in the run's own directory. A clean build is in a new one, so it finds nothing.
        self.env["FTLC_CACHE_DIR"] = str(self.work / "ftlc-cache")
        self.blood = config.get("blood")
        self.mcpp = config.get("mcpp")
        if self.mcpp:
            toolchains = self.mcpp["toolchains"]
            if self.candidate in toolchains:
                toolchains[self.candidate + AA] = toolchains[self.candidate]

    def fresh(self, name):
        return pathlib.Path(tempfile.mkdtemp(prefix=name + ".", dir=self.work))

    def rotate(self, items, r):
        k = r % len(items)
        return items[k:] + items[:k]

    def record(self, table, case, who, action):
        """Measures one build or run, unless this participant already failed this case."""
        if (table, case, who) in self.failures:
            return None
        try:
            sample, printed = timed(action, self.patience)
        except Failed as failure:
            self.failures[table, case, who] = str(failure)
            print(f"FAILED {table} / {case} / {who}: {failure}", file=sys.stderr, flush=True)
            return None
        self.results.setdefault(table, {}).setdefault(case, {}).setdefault(who, []).append(sample)
        return printed

    def check(self, table, case, who, printed):
        # An edit's value changes with the round, so only one round's outputs are compared with each other.
        self.outputs.setdefault((table, case, self.round), {}).setdefault(printed.strip(), set()).add(who)

    def program(self, exe, *arguments):
        return spawn(["taskset", "-c", self.cpu, str(exe), *map(str, arguments)], self.work, self.env)

    def compile_action(self, who, sources, exe, opt, cwd):
        c = self.cxx[who]
        return lambda: spawn([c["cxx"], *FLAGS, opt, *c["flags"], *map(str, sources), *c["link"], "-o", str(exe)], cwd,
                             self.env)

    def blood_action(self, project, exe, cache, extra=()):
        env = dict(self.env, BLOOD_CACHE_DIR=str(cache), **self.blood.get("env", {}))
        return lambda: spawn([self.blood["path"], "build", *extra, "-o", str(exe)], project, env)

    def mcpp_action(self, project, toolchain, extra=()):
        env = dict(self.env, **self.mcpp.get("env", {}))
        command = [self.mcpp.get("path", "mcpp"), "build", "--release", "--toolchain", toolchain, *extra]
        return lambda: spawn(command, project, env)

    # --- suites ---

    def kernels(self, r):
        kernels = HERE / "kernels"
        names = list(self.cxx) + (["blood"] if self.blood else [])
        built = {}
        for source in sorted({k[0] for k in KERNELS}):
            for who in self.rotate(names, r):
                exe = self.work / f"kernel-{source}-{len(built)}"
                if who != "blood":
                    action = self.compile_action(who, [kernels / f"{source}.cpp"], exe, "-O3", self.work)
                elif source == "five":
                    project = self.fresh("blood")
                    shutil.copytree(kernels / "blood", project, dirs_exist_ok=True)
                    action = self.blood_action(project, exe, self.fresh("cache"))
                else:
                    continue
                if self.record("Compile time of the kernels", source, who, action) is not None:
                    built[source, who] = exe
        for source, argument, size, long_enough in KERNELS:
            for who in self.rotate(names, r):
                exe = built.get((source, who))
                if not exe:
                    continue
                table = "Run time of the kernels" if long_enough else "Output only"
                printed = self.record(table, f"{source} {argument}", who, lambda: self.program(exe, argument, size))
                if printed is not None:
                    self.check(table, f"{source} {argument}", who, printed)
        for exe in built.values():
            exe.unlink()

    def single(self, r):
        names = list(self.cxx) + (["blood"] if self.blood else [])
        table = "One file (five kernels)"
        for mode, opt, blood_mode in (("release", "-O3", ()), ("debug", "-O0", ("--dev",))):
            for who in self.rotate(names, r):
                project = self.fresh("single")
                exe = project / "app"
                if who == "blood":
                    shutil.copytree(HERE / "kernels" / "blood", project, dirs_exist_ok=True)
                    source, old, new = project / "main.blood", "Lcg { s: 42 }", f"Lcg {{ s: {1000 + r} }}"
                    action = self.blood_action(project, exe, self.fresh("cache"), blood_mode)
                else:
                    shutil.copy(HERE / "kernels" / "five.cpp", project)
                    source, old, new = project / "five.cpp", "Lcg rng{42}", f"Lcg rng{{{1000 + r}}}"
                    action = self.compile_action(who, [source], exe, opt, project)
                for case, change in ((f"{mode}, clean", False), (f"{mode}, after one edit", True)):
                    if change:
                        text = source.read_text()
                        assert old in text, (source, old)
                        source.write_text(text.replace(old, new))
                    if self.record(table, case, who, action) is not None:
                        self.check(table, case, who, self.program(exe, "words", 200_000)[2])
                shutil.rmtree(project)

    def project_participants(self):
        found = [("headers", name) for name in self.cxx]
        if self.mcpp:
            found += [("modules", name) for name in self.mcpp["toolchains"]]
        if self.blood:
            found.append(("blood", "blood"))
        return found

    def project(self, r, modules):
        table = f"Project of {modules} modules"
        for form, name in self.rotate(self.project_participants(), r):
            who = name if form == "blood" else f"{name}, {form}"
            if name.endswith(AA):
                who = f"{name[:-len(AA)]}, {form}{AA}"
            top = self.fresh("project")
            root = top / "scale"
            gen.FORMS[form](root, modules)
            exe = top / "app"
            if form == "headers":
                builder = Headers(self.cxx[name], root, top / "objects", self.jobs, self.env)
                clean = build = lambda b=builder: b.build(exe)
            elif form == "blood":
                clean = build = self.blood_action(root, exe, self.fresh("cache"))
            else:
                toolchain = self.mcpp["toolchains"][name]
                clean = self.mcpp_action(root, toolchain, ["--cache", "off"])
                build = self.mcpp_action(root, toolchain)

            def output(where=root):
                found = exe
                if form == "modules":
                    found = max(where.glob("target/**/bin/scale"), key=lambda p: p.stat().st_mtime)
                return self.program(found)[2]

            try:
                for scenario in gen.SCENARIOS:
                    if scenario == "clean":
                        if self.record(table, scenario, who, clean) is None:
                            break
                        self.check(table, scenario, who, output())
                        if form == "modules":
                            # The first builds after --cache off redo more than the change.
                            build()
                            change = gen.edit(form, root, modules, "body", 900 + r)
                            build()
                            change.undo()
                            build()
                        continue
                    if scenario == "unchanged" and form == "headers":
                        continue
                    change = gen.edit(form, root, modules, scenario, 1 + r)
                    if self.record(table, scenario, who, build) is not None:
                        self.check(table, scenario, who, output())
                    change.undo()
                    build()
                if form == "modules":
                    second = top / "second"
                    shutil.copytree(root, second, ignore=shutil.ignore_patterns("target"))
                    action = self.mcpp_action(second, self.mcpp["toolchains"][name])
                    if self.record(table, "second directory, shared cache", who, action) is not None:
                        self.check(table, "second directory, shared cache", who, output(second))
            except Failed as failure:
                self.failures[table, "rebuild", who] = str(failure)
                print(f"FAILED {table} / {who}: {failure}", file=sys.stderr, flush=True)
            shutil.rmtree(top)

    def real(self, r, entry):
        table = entry["name"]
        names = list(self.mcpp["toolchains"])
        names = [n for n in names if n.removesuffix(AA) in entry.get("compilers", names)]
        for name in self.rotate(names, r):
            top = self.fresh("real")
            root = top / "tree"
            shutil.copytree(entry["dir"], root, symlinks=True, ignore=shutil.ignore_patterns("target", ".git"))
            toolchain = self.mcpp["toolchains"][name]
            clean, build = self.mcpp_action(root, toolchain, ["--cache", "off"]), self.mcpp_action(root, toolchain)
            try:
                if self.record(table, "clean", name, clean) is None:
                    continue
                implementation, interface = root / entry["impl"], root / entry["iface"]
                text = implementation.read_text()
                build()
                for change in (text + "\nint bench_settle() { return 0; }\n", text):
                    implementation.write_text(change)
                    build()
                # A function with external linkage: an unused static one is dropped, and then nothing is linked again.
                implementation.write_text(text + f"\nint bench_probe_{r}() {{ return 1; }}\n")
                self.record(table, "one implementation unit", name, build)
                implementation.write_text(text)
                build()
                lines = interface.read_text().split("\n")
                at = next(i for i, line in enumerate(lines) if line.startswith("export module "))
                interface.write_text("\n".join(lines[:at + 1] + [f"// change {r}"] + lines[at + 1:]))
                self.record(table, "comment in an interface", name, build)
                second = top / "second"
                shutil.copytree(root, second, symlinks=True, ignore=shutil.ignore_patterns("target"))
                self.record(table, "second directory, shared cache", name, self.mcpp_action(second, toolchain))
            except Failed as failure:
                self.failures[table, "rebuild", name] = str(failure)
                print(f"FAILED {table} / {name}: {failure}", file=sys.stderr, flush=True)
            finally:
                shutil.rmtree(top, ignore_errors=True)

    def self_build(self, r, sides):
        """Each side's compiler compiling its own sources in one command, as tools/perf.py does."""
        for name in self.rotate(list(sides), r):
            side, compiler, gen_dir, out = sides[name]

            def action(side=side, compiler=compiler, gen_dir=gen_dir, out=out):
                sources = f"{side.sources} {gen_dir}/runtime_embed.cpp {gen_dir}/libimage_embed.cpp"
                command = f"{compiler} {side.flags} -I{side.src} -I{gen_dir} {sources} -static -o {out}"
                return spawn(["sh", "-c", command], side.tree, dict(self.env, FTLC_NOCACHE="1"))

            self.record("Self-build in one command", "compile", name, action)

    def prepare_self_build(self):
        """Builds each side as releases are built, once and unmeasured."""
        sys.path.insert(0, str(ROOT / "tools"))
        import perf
        entry = self.config["self_build"]
        print("self-build: building each side as releases are built", flush=True)
        sides = {}
        for name, seed in entry.items():
            side = perf.upstream_side(self.work) if name == "upstream" else perf.candidate_side()
            directory = self.work / f"self-{name}"
            # mcxx's releases are built with a profile, upstream's are not.
            compiler = side.release(seed, directory, pgo=name == self.candidate)
            sides[name] = (side, compiler, directory / "gen", directory / "out")
            if name == self.candidate:
                sides[name + AA] = (side, compiler, directory / "gen", directory / "out-aa")
        return sides

    # --- report ---

    def version(self, command):
        try:
            return subprocess.run(command, capture_output=True, text=True, env=self.env).stdout.split("\n")[0]
        except OSError:
            return "?"

    def cell(self, samples):
        clean = [s["wall"] for s in samples if s["idle"] >= IDLE]
        walls = clean or [s["wall"] for s in samples]
        return min(walls), statistics.median(walls), bool(clean)

    def report(self):
        lines = ["# mcxx benchmark", ""]
        model = next((line.split(":", 1)[1].strip() for line in open("/proc/cpuinfo") if "model name" in line), "?")
        used = self.config.get("cpus", f"0-{os.cpu_count() - 1}")
        lines.append(f"{time.strftime('%Y-%m-%d %H:%M')}, {model}, CPUs {used} of {os.cpu_count()}, Linux "
                     f"{platform.release()}, {self.rounds} rounds.")
        lines.append("")
        for name, c in self.config["compilers"].items():
            lines.append(f"- {name}: {self.version([c['cxx'], '--version'])}")
        if self.blood:
            lines.append(f"- blood: {self.version([self.blood['path'], '--version'])}")
        if self.mcpp:
            lines.append(f"- {self.version([self.mcpp.get('path', 'mcpp'), '--version'])}")
        lines += ["",
                  f"Seconds, minimum / median of the samples taken with the machine at least {IDLE:.0%} idle; `*` marks "
                  "a cell with no such sample. `vs best` is the candidate's minimum over the best other minimum "
                  "(under 1 is faster).", ""]
        aa_worst = []
        for table, cases in self.results.items():
            if table == "Output only":
                continue
            columns = []
            for case in cases.values():
                columns += [who for who in case if who not in columns]
            columns.sort()
            lines += [f"## {table}", "",
                      "| | " + " | ".join(columns) + " | vs best |", "|---" * (len(columns) + 2) + "|"]
            for case, row in cases.items():
                cells, values = [], {}
                for who in columns:
                    if (table, case, who) in self.failures:
                        cells.append("fail")
                    elif who not in row:
                        cells.append("")
                    else:
                        low, median, clean = self.cell(row[who])
                        values[who] = low
                        cells.append(f"{low:.3f} / {median:.3f}" + ("" if clean else " *"))
                mine = [w for w in values if w.split(",")[0] == self.candidate and not w.endswith(AA)]
                preferred = [w for w in mine if w.endswith("modules")] or mine
                others = [v for w, v in values.items() if w.split(",")[0].removesuffix(AA) != self.candidate]
                ratio = f"{values[preferred[0]] / min(others):.2f}" if preferred and others else ""
                lines.append(f"| {case} | " + " | ".join(cells) + f" | {ratio} |")
                for who, value in values.items():
                    twin = who.removesuffix(AA)
                    if who.endswith(AA) and twin in values:
                        aa_worst.append((abs(value / values[twin] - 1), abs(value - values[twin]), table, case, twin))
            lines.append("")
        lines += ["## Checks", ""]
        different = {key: found for key, found in self.outputs.items() if len(found) > 1}
        lines.append(f"- Outputs: {len(self.outputs) - len(different)} comparisons found one output from every build"
                     + (f", **{len(different)} differ**:" if different else "."))
        for (table, case, r), found in different.items():
            lines.append(f"  - {table} / {case}, round {r + 1}: " + "; ".join(
                f"{', '.join(sorted(who))} printed `{text[:60]}`" for text, who in found.items()))
        if aa_worst:
            noisy = [a for a in aa_worst if a[0] > 0.03 and a[1] > 0.005]
            lines.append(f"- A/A: {len(aa_worst) - len(noisy)} of {len(aa_worst)} cells within 3% or 5 ms"
                         + (f"; worst {max(a[0] for a in noisy):.0%}:" if noisy else "."))
            for share, _, table, case, who in sorted(noisy, reverse=True)[:10]:
                lines.append(f"  - {table} / {case} / {who}: {share:.0%}")
        samples = [s for cases in self.results.values() for row in cases.values() for v in row.values() for s in v]
        busy = sum(s["idle"] < IDLE for s in samples)
        lines.append(f"- Load: {busy} of {len(samples)} samples were taken under 90% idle.")
        if self.failures:
            lines += ["", "## Failures", ""]
            for (table, case, who), text in self.failures.items():
                lines += [f"- {table} / {case} / {who}", "", "  ```", *("  " + t for t in text.split("\n")[-12:]), "  ```"]
        (self.out / "report.md").write_text("\n".join(lines) + "\n")
        raw = {table: cases for table, cases in self.results.items()}
        (self.out / "samples.json").write_text(json.dumps(raw))
        return bool(different or self.failures)


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--config", required=True, type=pathlib.Path)
    a.add_argument("--suites", default="kernels,single,project,real")
    a.add_argument("--rounds", type=int, default=5)
    a.add_argument("--out", type=pathlib.Path, default=pathlib.Path("bench-report"))
    args = a.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    run = Run(json.loads(args.config.read_text()), args.rounds, args.out.resolve())
    suites = args.suites.split(",")
    unknown = set(suites) - {"kernels", "single", "project", "real"}
    if unknown:
        sys.exit(f"no such suite: {', '.join(sorted(unknown))}")
    sides = run.prepare_self_build() if "real" in suites and run.config.get("self_build") else {}
    bad = False
    try:
        for r in range(args.rounds):
            run.round = r
            steps = []
            if "kernels" in suites:
                steps.append(("kernels", lambda: run.kernels(r)))
            if "single" in suites:
                steps.append(("single", lambda: run.single(r)))
            if "project" in suites:
                steps += [(f"project of {n}", lambda n=n: run.project(r, n))
                          for n in run.config.get("project_sizes", [200])]
            # Large projects take minutes per compiler, so they may take part in fewer rounds.
            if "real" in suites and r < run.config.get("real_rounds", args.rounds):
                if sides:
                    steps.append(("self-build", lambda: run.self_build(r, sides)))
                steps += [(e["name"], lambda e=e: run.real(r, e)) for e in run.config.get("real", [])]
            for name, step in steps:
                step()
                bad = run.report()
                print(f"round {r + 1} of {args.rounds}: {name} done; report in {run.out / 'report.md'}", flush=True)
    finally:
        shutil.rmtree(run.work, ignore_errors=True)
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
