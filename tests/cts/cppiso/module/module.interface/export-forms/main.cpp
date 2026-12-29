// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

#include <cstdio>
import facade;
int main() {
    Point p{1, -2};
    Box b(7);
    Box<bool> f(false);
    util::Index green = static_cast<int>(util::Color::Green);
    std::printf("%d %d %d %d %d %d\n", both(p), green, util::visible(), kind(3), b.v, f.v);
}
