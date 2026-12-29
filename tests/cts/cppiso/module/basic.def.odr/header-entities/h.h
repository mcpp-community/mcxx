// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

#pragma once
#include <cstdio>
struct P { int x; int sum() const { return x + 1; } };
template <class T> struct Box { static int next() { static int n = 0; return ++n; } };
inline int shared_counter = 0;
inline int bump() { static int n = 0; return ++n; }
template <class T> T& slot() { static T v{}; return v; }
