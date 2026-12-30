// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

module;
#include <typeinfo>
export module a;
import c;
struct S { char c[4]; int id() { return 1; } };
enum class E : char { x };
template <class T> struct V {};
export int fa() {
    Box<S> s;
    Box<E> e;
    return s.size() * 1000 + e.size() * 100 + which(S{});
}
export void thrown(int which) {
    if (which == 0) throw S{};
    if (which == 1) throw E::x;
    throw V<int>{};
}
export const std::type_info* type() { return &typeid(S); }
