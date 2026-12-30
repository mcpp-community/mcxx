#!/usr/bin/env python3
# Apache License 2.0, see LICENSE-APACHE
# Copyright (c) 2026 mcpp-community

"""Lay out an mcpp toolchain directory around mcxx.

  toolchain.py MCXX DIR

Then `[toolchain] default = { path = "DIR" }` in mcpp.toml, or MCPP_TOOLCHAIN=path:DIR.
"""
import os
import pathlib
import shutil
import sys

# mcpp takes the family from the driver's name; mcxx answers as GCC under these names.
DRIVERS = ("g++", "gcc", "c++")
# Where mcpp looks for the sources of `import std;`, which mcxx itself provides.
VERSION = "16.2.0"
STD = {"std.cc": "export module std;\n", "std.compat.cc": "export module std.compat;\nexport import std;\n"}


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    mcxx, root = pathlib.Path(sys.argv[1]).resolve(), pathlib.Path(sys.argv[2])
    if not mcxx.is_file():
        sys.exit(f"{mcxx}: no such compiler")
    bits = root / "include" / "c++" / VERSION / "bits"
    for directory in (root / "bin", bits):
        directory.mkdir(parents=True, exist_ok=True)
    # A compiler inside DIR makes a directory that can be moved or packaged: it holds no path of this machine.
    package = root.resolve() in mcxx.parents
    for name in DRIVERS:
        link = root / "bin" / name
        link.unlink(missing_ok=True)
        link.symlink_to(os.path.relpath(mcxx, link.parent) if package else mcxx)
    for name, text in STD.items():
        (bits / name).write_text(text)
    # mcxx is no archiver. Without one in DIR, mcpp takes the ar of the machine it runs on.
    if not package and (ar := shutil.which("ar")):
        link = root / "bin" / "ar"
        link.unlink(missing_ok=True)
        link.symlink_to(ar)


if __name__ == "__main__":
    main()
