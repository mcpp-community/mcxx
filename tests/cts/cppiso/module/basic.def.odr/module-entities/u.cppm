// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

export module u;
import m;
export int u_tick() { return tick(); }
export int u_count() { return count<int>(); }
export int* u_var() { return &var; }
export int* u_tv() { return &tv<int>; }
export int u_add() { return C<int>{}.add(); }
export bool u_is_w(V* p) { return dynamic_cast<W*>(p) != nullptr; }
export int u_catch() { try { boom(); } catch (const E& e) { return e.code; } return 0; }
