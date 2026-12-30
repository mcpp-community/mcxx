// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

export module m;
export template <class T, int N = sizeof(T)>
static int f(T) { return N; }
