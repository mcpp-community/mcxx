# mcxx

A C23 and C++23 compiler for C++ Modules, used with [mcpp](https://github.com/mcpp-community/mcpp). It runs on
x86-64 Linux and writes static executables.

## Install

```sh
xlings install mcpp -y
curl -LO https://github.com/mcpp-community/mcxx/releases/download/0.0.1.053/mcxx-0.0.1.053-x86_64-linux.tar.gz
tar -xzf mcxx-0.0.1.053-x86_64-linux.tar.gz
export MCPP_TOOLCHAIN=path:$PWD/mcxx-0.0.1.053-x86_64-linux
```

## Hello, C++ Modules!

```sh
mcpp new hello && cd hello
```

`src/hello.cppm`:

```cpp
export module hello;
import std;

export void hello() { std::println("Hello, C++ Modules!"); }
```

`src/main.cpp`:

```cpp
import hello;

int main() { hello(); }
```

```sh
mcpp run
```

## Documentation

- [C++ modules](docs/modules.md)
- [Faster rebuilds](docs/rebuilds.md)
- [Build from source](docs/build.md)
- The language, library and diagnostics are [FTLC's](ftlc/docs/start-here.md).

mcxx is based on [FTLC](https://github.com/rysana-os/ftlc) 0.5.3, whose code under [`ftlc/`](ftlc) is MIT with a
runtime exception ([ftlc/LICENSE](ftlc/LICENSE)); what mcxx adds is Apache 2.0 ([LICENSE-APACHE](LICENSE-APACHE)).
