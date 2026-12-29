// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

#include <cstdio>
import m;
int main() {
    lib::Item a{10};
    lib::Other b{20};
    std::printf("%d\n", lib::twice(lib::total(a, b)));
}
