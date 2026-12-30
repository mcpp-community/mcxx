// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

export module m:base;
import std;
export namespace app {
template <class Signature> using Function = std::function<Signature>;
}
