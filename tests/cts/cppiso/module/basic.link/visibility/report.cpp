// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

module diag;
using Where = Loc;  // an alias here must not hide Loc from the other units
int report(Loc at, const char* text) { return at.line + (text[0] == 'b'); }
int report(const char*) { return 1; }
int twice(int x) { return 2 * x; }
