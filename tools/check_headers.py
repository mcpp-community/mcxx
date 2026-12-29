#!/usr/bin/env python3
# Apache License 2.0, see LICENSE-APACHE
# Copyright (c) 2026 mcpp-community

"""The global module fragments of the module units include only what a module cannot give.

  check_headers.py    list the includes that are not allowed, and fail if there are any

Allowed: X-macro lists (.def), which only define macros; <setjmp.h> in a unit that calls setjmp, which only a macro provides; support/sanity.h, the checks of the host,
in support.cpp; and anything in modules/sys, the one module for system headers. An include after the module declaration
adds nothing to the global module.
"""
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
MODULE = re.compile(r"^(export )?module [\w.]+(:[\w.]+)?;", re.M)
INCLUDE = re.compile(r'^[ \t]*#[ \t]*include[ \t]*([<"][^>"\n]+[>"])', re.M)


def offences():
    for f in sorted([*(ROOT / "src").rglob("*"), *(ROOT / "ftlc/src").rglob("*"), *(ROOT / "modules").rglob("*")]):
        rel = f.relative_to(ROOT).as_posix()
        # ftlc/src/rt is the library that user programs include.
        if f.suffix not in (".cpp", ".cppm") or rel.startswith(("ftlc/src/rt/", "modules/sys/")):
            continue
        text = f.read_text(errors="replace")
        declaration = MODULE.search(text)
        if not declaration:
            continue
        calls_setjmp = re.search(r"\bsetjmp\s*\(", text)
        for header in INCLUDE.findall(text[:declaration.start()]):
            if header.endswith('.def"') or (header in ("<setjmp.h>", "<csetjmp>") and calls_setjmp):
                continue
            if header == '"support/sanity.h"' and rel == "ftlc/src/support/support.cpp":
                continue
            yield rel, header


def main():
    found = list(offences())
    for rel, header in found:
        print(f"{rel}: #include {header} in the global module fragment")
    print(f"headers: {len(found)} includes not allowed")
    return 1 if found else 0


if __name__ == "__main__":
    sys.exit(main())
