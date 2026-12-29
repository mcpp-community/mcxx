// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

export module m;
export int f();
export struct S;
export extern int x;
export template <class T> struct Box;
int f() { return 1; }
struct S { int v = 2; };
int x = 3;
template <class T> struct Box { T v = 4; };
export namespace api {
using ::f;
using ::S;
using ::x;
using ::Box;
}
export int f();
