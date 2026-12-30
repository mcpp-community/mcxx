// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

module;
#include <cstdio>
export module m;
int secret(int v) { return v + 100; }
export template <class T> struct S {
  T v;
  T get() const;
  template <class U> U as() const;
  static int hits;
  friend bool operator==(const S& a, const S& b) { return a.v == b.v; }
};
template <class T> T S<T>::get() const { return static_cast<T>(secret(v)); }
template <class T> template <class U> U S<T>::as() const { ++hits; return static_cast<U>(get()); }
template <class T> int S<T>::hits = 0;
export template <class T> S<T> wrap(T v) { return {v}; }
template <> struct S<bool> { bool v; int get() const { return secret(7); } };
export template <class T> concept Small = sizeof(T) <= 4;
export template <Small T> int size_of(T) { return sizeof(T); }
export template <class T> int size_of(T) requires(!Small<T>) { return 100 + sizeof(T); }
