// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

export module m;
export inline int tick() { static int n = 0; return ++n; }
export template <class T> int count() { static int n = 0; return ++n; }
export inline int var = 5;
export template <class T> T tv = T(3);
export template <class T> struct C { static inline int k = 0; int add() { return ++k; } };
export struct V { virtual int f() const { return 1; } virtual ~V() = default; };
export struct W : V { int f() const override { return 2; } };
export V* make() { return new W; }
export struct E { int code; };
export void boom() { throw E{4}; }
