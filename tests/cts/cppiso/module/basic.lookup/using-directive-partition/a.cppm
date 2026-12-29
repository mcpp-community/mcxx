// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

export module m:a;
namespace lib { int f() { return 3; } }
using namespace lib;
export int a() { return f(); }
