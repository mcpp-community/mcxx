# C++ modules

```sh
mcxx -fmodules app.cpp shape.cppm shape_impl.cpp -o app   # one command: in any order
mcxx -fmodules -c shape.cppm                              # or unit by unit, interfaces first
mcxx -fmodules -c app.cpp && mcxx app.o shape.o -o app
```

`import std;` and `import std.compat;` work with or without `-fmodules`; named modules and partitions need it.
There are no header units (`import <vector>;`).

With `-c`, an interface unit also writes its compiled interface to `gcm.cache/<module>.gcm`, or where
`-fmodule-mapper=<file>` says, and importers read it. A compiled interface is the interface's source and options,
not a parsed form: the link compiles every unit together, as for any objects. Objects can only be linked by mcxx.

The cases in [`tests/cts/cppiso`](../tests/cts/cppiso), one directory per clause of the standard, say what is checked.

## With mcpp

Installed as `g++`, mcxx answers a build system as GCC does, so [mcpp](https://github.com/mcpp-community/mcpp) uses it
as a toolchain. A release archive already has that layout; for a compiler you built, `tools/toolchain.py <mcxx> <dir>`
makes the directory. Select it for one command or in `mcpp.toml`:

```sh
MCPP_TOOLCHAIN=path:<dir> mcpp build
```

```toml
[toolchain]
default = { path = "<dir>" }
```

See also [faster rebuilds](rebuilds.md).
