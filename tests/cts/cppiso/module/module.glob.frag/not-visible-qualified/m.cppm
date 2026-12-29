// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

module;
#include "h.h"
export module m;
export int f() { return from_header() + counter + ns::nsf(1); }
