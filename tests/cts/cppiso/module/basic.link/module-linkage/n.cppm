// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

export module n;
int counter = 100;
void bump() { counter += 1; }
export int other() {
    bump();
    return counter;
}
