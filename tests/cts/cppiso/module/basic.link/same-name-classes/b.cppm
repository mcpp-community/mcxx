// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

export module b;
struct S { long w = 2, z = 0; };
export int fb() { return int(S{}.w); }
