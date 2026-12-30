// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

#include <cstdio>
import m;

int main() {
    IR::Inst i{3};
    Base<int> b;
    Base<int>::In in;
    Base<int>::Deep<char> d;
    std::printf("%d %d %d %d %d\n", Base<int>::fn(&i), b.body(&i), b.result(&i)->id, in.nested(&i), d.deep(&i));
}
