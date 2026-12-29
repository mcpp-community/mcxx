// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

export module a;
template <class T> int h(T) { return 1; }
template <class T> int k() { return 0; }
template <> int k<int>() { return 10; }
export template <class T> int fa(T t) { return h(t); }
export int sa() { return k<int>(); }
