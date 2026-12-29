// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

#include <cstdio>
import shape;
int main() {
    shapes::Circle a(1), b(2);
    const shapes::Shape* all[] = {&a, &b};
    std::printf("%.0f %d\n", shapes::total(all, 2), shapes::Shape::count);
}
