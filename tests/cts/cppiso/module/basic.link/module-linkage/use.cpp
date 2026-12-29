// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

module m;
struct Impl;
extern int counter;
Impl* make();
int value(Impl*);
void bump();
int run() {
    bump();
    return value(make()) + counter;
}
