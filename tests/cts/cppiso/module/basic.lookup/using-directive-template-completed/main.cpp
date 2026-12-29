// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

#include <cstdio>
import m;

template <class T> struct Holder { Base<T> b; };
using Alias = Base<long>;

int main() {
    IR::Inst i{3};
    Holder<int> h;
    Alias a;
    std::printf("%d %d\n", h.b.positive(&i), a.positive(&i));
}
