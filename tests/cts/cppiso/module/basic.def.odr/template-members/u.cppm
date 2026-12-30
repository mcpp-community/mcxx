// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

export module u;
import m;
export int u_use() { S<int> s{1}; return s.get() + s.as<long>() + S<int>::hits; }
