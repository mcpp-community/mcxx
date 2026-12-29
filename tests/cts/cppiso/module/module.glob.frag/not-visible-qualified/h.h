// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

#pragma once
inline int from_header() { return 4; }
inline int counter = 2;
namespace ns { inline int nsf(int a) { return a; } inline int nsf(double) { return 9; } }
