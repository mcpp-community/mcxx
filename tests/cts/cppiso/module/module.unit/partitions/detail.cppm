// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

module shape:detail;
namespace shapes {
inline double checked(double x) { return x < 0 ? 0 : x; }
}
