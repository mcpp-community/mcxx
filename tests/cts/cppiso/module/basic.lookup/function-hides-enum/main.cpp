// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

#include <cstdio>
import m;
import other;
int main() {
    enum lib::resources r = lib::preference();
    lib::options o;
    std::printf("%d %d %d %d\n", lib::resources(2), int(r), int(o.wanted), other::resources::count);
}
