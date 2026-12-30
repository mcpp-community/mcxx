// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

module m;
struct Impl { int n; };
int counter = 0;
static Impl one{40};
Impl* make() { return &one; }
int value(Impl* p) { return p->n; }
void bump() { counter = 2; }
