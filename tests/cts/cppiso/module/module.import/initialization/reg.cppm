// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

module;
#include <cstdio>
export module reg;
export struct Tracer {
    Tracer(const char* name) { std::puts(name); }
};
export Tracer first{"reg"};
