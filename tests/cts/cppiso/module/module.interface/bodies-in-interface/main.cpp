// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

#include <cstdio>
import m;

int main() {
    Square q;
    const Shape& s = q;
    report(s.sides());
    report(s.tag());
    report(Shape::twice(4));
    report(s.plus(1));
    report(s.seven());
    report(peek(s));
    report(s(10));
    report(Box<int>{9}.get());
    report(Box<int>{9}.half());
    report(kind<int>());
    report(kind<char>());
    report(dflt());
    report(make().sides());
    report(from_macro());
    report(chosen());
    report(hidden());
    std::printf("\n");
}
