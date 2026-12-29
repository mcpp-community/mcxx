// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

export module b;
template <class T> int h(T) { return 2; }
template <class T> int k() { return 0; }
template <> int k<int>() { return 20; }
export template <class T> int fb(T t) { return h(t); }
export int sb() { return k<int>(); }
