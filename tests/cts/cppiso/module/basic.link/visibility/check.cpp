// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

// Defining check() redeclares an imported function, then picks among the imported overloads.
module diag;
int check(Loc at) { return report(at, "boom") + report("x"); }  // 41 + 1
