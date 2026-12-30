// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

export module m;
namespace lib { export int count = 7; export int f() { return 1; } }
using namespace lib;
export int g() { return f() + count; }
