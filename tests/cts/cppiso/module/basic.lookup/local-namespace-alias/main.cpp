// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

namespace a { int v = 0; }
int main() {
    namespace b = a;
    struct C {
        int get() {
            struct D { int get() { return b::v; } };
            return b::v + D{}.get();
        }
    };
    auto lambda = [] { return b::v; };
    return C{}.get() + lambda();
}
