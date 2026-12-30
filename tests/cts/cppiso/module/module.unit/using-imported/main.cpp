// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

#include <cstdio>
import m;
int main() {
    app::Key k{app::epoch};
    app::Tier t = app::Tier::high;
    std::printf("%d %d %d\n", app::total(), k.n, int(t));
}
