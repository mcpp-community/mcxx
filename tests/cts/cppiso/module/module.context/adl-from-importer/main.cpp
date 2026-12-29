// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

import m;
namespace u { struct X {}; int look(X) { return 0; } }
int main() { return call(u::X{}); }
