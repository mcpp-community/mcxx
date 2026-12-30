// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

module;
#include <typeinfo>
export module b;
import c;
struct S { char c[12]; int id() { return 2; } };
enum class E : long { x };
template <class T> struct V {};
export int fb() {
    Box<S> s;
    Box<E> e;
    return s.size() * 1000 + e.size() * 100 + which(S{});
}
export int caught(void (*f)(int), int which) {
    try {
        f(which);
    } catch (S&) {
        return 1;
    } catch (E) {
        return 1;
    } catch (V<int>&) {
        return 1;
    } catch (...) {
        return 0;
    }
    return 1;
}
export bool same(const std::type_info* t) { return *t == typeid(S); }
