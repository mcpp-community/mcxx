// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

module;
#include "h.h"
export module b;
export int b_bump() { return bump(); }
export int b_next() { return Box<int>::next(); }
export int* b_counter() { return &shared_counter; }
export int& b_slot() { return slot<int>(); }
export int b_take(P p) { return p.sum(); }
