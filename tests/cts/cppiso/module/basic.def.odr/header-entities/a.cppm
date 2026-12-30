// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

module;
#include "h.h"
export module a;
export using ::P;
export int a_bump() { return bump(); }
export int a_next() { return Box<int>::next(); }
export int* a_counter() { return &shared_counter; }
export int& a_slot() { return slot<int>(); }
export P a_make() { return {1}; }
