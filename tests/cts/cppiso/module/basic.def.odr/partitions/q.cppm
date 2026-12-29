// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

module;
#include "h.h"
export module m:q;
export int q_bump() { return bump(); }
export template <class T> int q_slot() { return ++slot<T>(); }
