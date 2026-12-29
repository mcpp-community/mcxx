# Apache License 2.0, see LICENSE-APACHE
# Copyright (c) 2026 mcpp-community

"""The benchmark project: one program of N modules in three forms, and the edits the benchmark makes to it.

Forms: "headers" (a header and a source file per module), "modules" (C++ modules built by mcpp) and "blood". Every form
prints the same line, before and after each edit."""
import pathlib


def name(m):
    return f"m{m:03d}"


def constants(m):
    return 17 + m % 41, 3 + m % 11, 200 + m % 50


def split(modules):
    """The module written as an interface and an implementation unit, the one most edits are made in."""
    return modules // 2


BODY = """using u64 = std::uint64_t;

struct Item {{
    std::string key;
    u64 value, weight;
}};

enum class Kind {{ Small, Medium, Large }};

static Kind kind_of(u64 v) {{
    if (v < 100) return Kind::Small;
    if (v < 1000) return Kind::Medium;
    return Kind::Large;
}}

static std::vector<Item> build(u64 n, u64 seed) {{
    std::vector<Item> items;
    items.reserve(n);
    u64 s = seed;
    for (u64 i = 0; i < n; ++i) {{
        s = s * 6364136223846793005ull + 1442695040888963407ull;
        u64 v = (s >> 33) % 5000;
        items.push_back(Item{{"k" + std::to_string(v % {mod}), v, i}});
    }}
    return items;
}}

static u64 score(const std::vector<Item>& items) {{
    u64 total = 0;
    for (const Item& it : items) {{
        switch (kind_of(it.value)) {{
        case Kind::Small: total += it.value; break;
        case Kind::Medium: total += it.value * 2; break;
        case Kind::Large: total += it.value / 3 + {bias}; break;
        }}
    }}
    return total;
}}

static u64 grouped(const std::vector<Item>& items) {{
    std::unordered_map<std::string, u64> sums;
    for (const Item& it : items) sums[it.key] += it.value;
    u64 best = 0;
    for (const auto& [key, sum] : sums) best = std::max<u64>(best, sum + key.size());
    return best;
}}
"""

RUN = """u64 run(u64 seed) {{
    std::vector<Item> items = build({items}, seed);
    std::sort(items.begin(), items.end(), [](const Item& a, const Item& b) {{
        return a.value != b.value ? a.value > b.value : a.weight < b.weight;
    }});
    u64 top = 0;
    for (std::size_t i = 0; i < std::min<std::size_t>(items.size(), 10); ++i) top += items[i].value;
    return score(items) + grouped(items) + top;
}}
"""

SYSTEM = ["algorithm", "cstdint", "string", "unordered_map", "vector"]


def inline_bias(m):
    return f"inline std::uint64_t bias() {{ return {constants(m)[1]}; }}"


def cpp_texts(m):
    mod, bias, items = constants(m)
    return BODY.format(mod=mod, bias=bias), RUN.format(items=items)


def write_headers(root, modules):
    root.mkdir(parents=True)
    includes = "".join(f"#include <{h}>\n" for h in SYSTEM)
    for m in range(modules):
        n = name(m)
        body, run = cpp_texts(m)
        (root / f"{n}.hpp").write_text(
            f"#pragma once\n#include <cstdint>\nnamespace {n} {{\n{inline_bias(m)}\nstd::uint64_t run(std::uint64_t seed);\n}}\n")
        (root / f"{n}.cpp").write_text(f'#include "{n}.hpp"\n{includes}\nnamespace {n} {{\n{body}\n{run}}}\n')
    heads = "".join(f'#include "{name(m)}.hpp"\n' for m in range(modules))
    calls = "".join(f"    total += {name(m)}::run({m + 1});\n" for m in range(modules))
    calls += f"    total += {name(split(modules))}::bias();\n"
    (root / "main.cpp").write_text(
        f"{heads}#include <cstdio>\n\nint main() {{\n    std::uint64_t total = 0;\n{calls}"
        '    std::printf("%llu\\n", static_cast<unsigned long long>(total));\n}\n')


def write_modules(root, modules):
    src = root / "src"
    src.mkdir(parents=True)
    for m in range(modules):
        n = name(m)
        body, run = cpp_texts(m)
        head = f"export module scale.{n};\nimport std;\n\nexport namespace {n} {{\n{inline_bias(m)}\n}}\n"
        if m == split(modules):
            (src / f"{n}.cppm").write_text(f"{head}\nexport namespace {n} {{\nstd::uint64_t run(std::uint64_t seed);\n}}\n")
            (src / f"{n}_impl.cpp").write_text(f"module scale.{n};\nimport std;\n\nnamespace {n} {{\n{body}\n{run}}}\n")
        else:
            (src / f"{n}.cppm").write_text(f"{head}\nnamespace {n} {{\n{body}\nexport {run}}}\n")
    imports = "".join(f"import scale.{name(m)};\n" for m in range(modules))
    calls = "".join(f"    total += {name(m)}::run({m + 1});\n" for m in range(modules))
    calls += f"    total += {name(split(modules))}::bias();\n"
    (src / "main.cpp").write_text(
        f"import std;\n{imports}\nint main() {{\n    std::uint64_t total = 0;\n{calls}"
        '    std::println("{}", total);\n}\n')
    (root / "mcpp.toml").write_text(
        '[package]\nname = "scale"\nversion = "0.1.0"\n\n[language]\nstandard = "c++23"\n\n'
        '[targets.scale]\nkind = "bin"\nmain = "src/main.cpp"\n\n[build]\ncxxflags = ["-march=x86-64-v3"]\n')


BLOOD = """namespace scale.{n}

pub struct Item {{ key: str, value: u64, weight: u64 }}

pub enum Kind {{ Small, Medium, Large }}

pub fn bias() -> u64 {{ {bias} }}

fn kind_of(v: u64) -> Kind {{
    if v < 100 {{
        .Small
    }} else if v < 1000 {{
        .Medium
    }} else {{
        .Large
    }}
}}

fn build(n: u64, seed: u64) -> Vec<Item> {{
    let items = Vec.with_capacity<Item>(n)
    let s = seed
    for i in 0..n {{
        s = s.wrapping_mul(6364136223846793005).wrapping_add(1442695040888963407)
        let v = (s >> 33) % 5000
        items.push(Item {{ key: "k${{v % {mod}}}", value: v, weight: i }})
    }}
    items
}}

fn score(items: Vec<Item>) -> u64 {{
    let total: u64 = 0
    for it in items {{
        total += match kind_of(it.value) {{
            .Small => it.value,
            .Medium => it.value * 2,
            .Large => it.value / 3 + {bias},
        }}
    }}
    total
}}

fn grouped(items: Vec<Item>) -> u64 {{
    let sums: Map<str, u64> = Map.new()
    for it in items {{
        let _ = sums.update_or_insert_str(it.key, {{ => it.value }}, {{ mut v => v += it.value }})
    }}
    let best: u64 = 0
    sums.for_each {{ key, sum => best = std.num.max(best, sum + key.len()) }}
    best
}}

pub fn run(seed: u64) -> u64 {{
    let items = build({items}, seed)
    items.sort_by {{ a, b =>
        if a.value != b.value {{ b.value.cmp(a.value) }} else {{ a.weight.cmp(b.weight) }}
    }}
    let top: u64 = 0
    for i in 0..std.num.min(items.len(), 10) {{ top += items[i].value }}
    score(items) + grouped(items) + top
}}
"""


def write_blood(root, modules):
    root.mkdir(parents=True)
    for m in range(modules):
        mod, bias, items = constants(m)
        (root / f"{name(m)}.blood").write_text(BLOOD.format(n=name(m), mod=mod, bias=bias, items=items))
    calls = "".join(f"    total += scale.{name(m)}.run({m + 1})\n" for m in range(modules))
    calls += f"    total += scale.{name(split(modules))}.bias()\n"
    (root / "main.blood").write_text(
        "namespace scale\n\npub fn main() needs { std.sys.Stdio } fails { std.sys.IoError } {\n"
        f'    let total: u64 = 0\n{calls}    std.sys.Stdio.write_out("$total\\n")?\n}}\n')
    (root / "package.blood").write_text('Package {\n    name: "scale"\n    version: "0.1.0"\n    entry: "scale.main"\n}\n')


FORMS = {"headers": write_headers, "modules": write_modules, "blood": write_blood}

# The scenarios, in the order they are measured. "clean" and "unchanged" edit nothing.
SCENARIOS = ["clean", "unchanged", "comment", "body", "interface body", "private signature", "exported signature",
             "new unit", "new import"]


class Edit:
    """The changes of one scenario, kept so that they can be undone."""

    def __init__(self):
        self.before = {}

    def write(self, path, text):
        self.before.setdefault(path, path.read_text() if path.exists() else None)
        path.write_text(text)

    def replace(self, path, old, new):
        text = path.read_text()
        if old not in text:
            raise ValueError(f"{path}: {old!r} is not there")
        self.write(path, text.replace(old, new, 1))

    def undo(self):
        for path, text in self.before.items():
            if text is None:
                path.unlink()
            else:
                path.write_text(text)


def edit(form, root, modules, scenario, stamp):
    """Makes the scenario's change to a written project and returns it. `stamp` makes each change new to every cache."""
    change = Edit()
    m = split(modules)
    n, o, added = name(m), name(m + 1), name(modules)
    if scenario in ("clean", "unchanged"):
        return change
    sources = root / "src" if form == "modules" else root
    if form == "blood":
        unit, main = root / f"{n}.blood", root / "main.blood"
        call = f"total += scale.{n}.run({m + 1})"
    else:
        main = sources / "main.cpp"
        unit = sources / (f"{n}_impl.cpp" if form == "modules" else f"{n}.cpp")
        interface = sources / (f"{n}.cppm" if form == "modules" else f"{n}.hpp")
        call = f"total += {n}::run({m + 1})"
    bias = constants(m)[1]
    if scenario == "comment":
        anchor = "    let items = build(" if form == "blood" else "    std::vector<Item> items = build("
        change.replace(unit, anchor, f"    // change {stamp}\n{anchor}")
    elif scenario == "body":
        change.replace(unit, "it.value / 3 + ", f"it.value / 3 + {100 + stamp} + ")
    elif scenario == "interface body":
        if form == "blood":
            change.replace(unit, f"pub fn bias() -> u64 {{ {bias} }}", f"pub fn bias() -> u64 {{ {bias + stamp} }}")
        else:
            change.replace(interface, f"return {bias}; }}", f"return {bias + stamp}; }}")
    elif scenario == "private signature":
        if form == "blood":
            change.replace(unit, "fn score(items: Vec<Item>)", "fn score(items: Vec<Item>, extra: u64)")
            change.replace(unit, "let total: u64 = 0", "let total: u64 = extra")
        else:
            change.replace(unit, "score(const std::vector<Item>& items)", "score(const std::vector<Item>& items, u64 extra)")
            change.replace(unit, "u64 total = 0;", "u64 total = extra;")
        change.replace(unit, "score(items) + grouped", f"score(items, {stamp}) + grouped")
    elif scenario == "exported signature":
        if form == "blood":
            change.replace(unit, "pub fn run(seed: u64)", "pub fn run(seed: u64, extra: u64)")
        else:
            change.replace(interface, "run(std::uint64_t seed);", "run(std::uint64_t seed, std::uint64_t extra);")
            change.replace(unit, "u64 run(u64 seed)", "u64 run(u64 seed, u64 extra)")
        change.replace(unit, "grouped(items) + top", "grouped(items) + top + extra")
        change.replace(main, call, call[:-1] + f", {stamp})")
    elif scenario == "new unit":
        if form == "blood":
            change.write(root / f"{added}.blood", f"namespace scale.{added}\n\npub fn value() -> u64 {{ {stamp} }}\n")
            change.replace(main, call, f"total += scale.{added}.value()\n    {call}")
            return change
        if form == "headers":
            change.write(sources / f"{added}.hpp",
                         f"#pragma once\n#include <cstdint>\nnamespace {added} {{\nstd::uint64_t value();\n}}\n")
            change.write(sources / f"{added}.cpp",
                         f'#include "{added}.hpp"\nnamespace {added} {{\nstd::uint64_t value() {{ return {stamp}; }}\n}}\n')
            change.write(main, f'#include "{added}.hpp"\n' + main.read_text())
        else:
            change.write(sources / f"{added}.cppm",
                         f"export module scale.{added};\nimport std;\n\nexport namespace {added} {{\n"
                         f"std::uint64_t value() {{ return {stamp}; }}\n}}\n")
            change.replace(main, "import std;\n", f"import std;\nimport scale.{added};\n")
        change.replace(main, call, f"total += {added}::value();\n    {call}")
    elif scenario == "new import":
        if form == "blood":
            change.replace(unit, "score(items) + grouped", f"scale.{o}.bias() + score(items) + grouped")
            return change
        if form == "headers":
            change.replace(unit, f'#include "{n}.hpp"\n', f'#include "{n}.hpp"\n#include "{o}.hpp"\n')
        else:
            change.replace(unit, "import std;\n", f"import std;\nimport scale.{o};\n")
        change.replace(unit, "score(items) + grouped", f"{o}::bias() + score(items) + grouped")
    else:
        raise ValueError(scenario)
    return change
