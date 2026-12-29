// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

module;
#include <string>
export module m;
namespace lib { int f(int v) { return v + 1; } int count = 7; }
namespace other { int h() { return 4; } }
using namespace lib;
export namespace api {
using namespace other;
template <class T> int g(T v) { return f(v) + count + h(); }
template <class T> struct S { int get() { return f(1) + h(); } };
int inside() { return h(); }
}
using namespace std;
export template <class T> int len(T) { string s = "abc"; return static_cast<int>(s.size()); }
