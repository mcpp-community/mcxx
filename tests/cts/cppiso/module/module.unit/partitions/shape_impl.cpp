// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

module shape;
import :detail;
namespace shapes {
int Shape::count = 0;
double total(const Shape* const* v, int n) {
    double t = 0;
    for (int i = 0; i < n; ++i) t += v[i]->area();
    return checked(t);
}
}
