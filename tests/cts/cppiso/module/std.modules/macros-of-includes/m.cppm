// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

module;
#include <cerrno>
#include <climits>
export module m;
import std;
export int positive() { errno = 0; return INT_MAX > 0 ? errno : 1; }
