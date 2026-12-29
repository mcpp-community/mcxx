// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

export module m;
int helper(long) { return 0; }
export template <class T> int call(T t) { return helper(t); }
