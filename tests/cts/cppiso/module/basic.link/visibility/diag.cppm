// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

export module diag;
export struct Loc { int line; };
export template <int N> struct Tag {};
export int report(Loc at, const char* text);
export int report(const char* text);
export template <class T> int report(Tag<sizeof(T)>, const T&) { return 0; }
export int check(Loc at);
export namespace scale {
enum { Base = 1 };
constexpr int Unit = 1;  // external linkage in a module interface, without inline
}
export template <class T> T twice(T x) = delete;
export int twice(int x);
export namespace detail { struct Note { int bias = 0; }; }
export namespace view {
using namespace detail;
template <class Add> int visit(const Note* note, Add add) { return add(note->bias); }
}
