// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

export module m;
template <class T> int f(T);
export template <class T> int f(T) { return 0; }
