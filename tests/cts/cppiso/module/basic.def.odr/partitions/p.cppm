// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

module;
#include "h.h"
export module m:p;
export int p_bump() { return bump(); }
export template <class T> int p_slot() { return ++slot<T>(); }
