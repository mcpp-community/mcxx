// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

export module m;
export template <class T> struct S { static int id() { return 1; } };
export {
  template <class T> struct S<T*> { static int id() { return 2; } };
  template <> struct S<int> { static int id() { return 3; } };
}
export namespace n {
template <class T> struct B { static int id() { return 4; } };
template <class T> struct B<T*> { static int id() { return 5; } };
}
