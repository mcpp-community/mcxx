// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

export module m;
template <class T> concept Priv = sizeof(T) == 1;
export template <class T> concept Small = Priv<T>;
export template <Priv T> int f(T) { return 1; }
export template <class T> int f(T) { return 2; }
export template <class T> struct S { int get() { if constexpr (Priv<T>) return 1; else return 2; } };
export template <class T> int g(T) requires Priv<T> { return 1; }
export template <class T> int g(T) { return 2; }
