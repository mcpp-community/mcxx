// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

module;
#include <cstdio>
export module m;
#define WANT_B 1
import a;
// b comes with it
#if WANT_B
export import b;
#endif
export void show() { std::printf("%d %d\n", fa(), fb()); }
