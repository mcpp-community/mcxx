// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

export module m;
export struct S;
export S* make();
module :private;
struct S { int x; };
S* make() { static S s{0}; return &s; }
