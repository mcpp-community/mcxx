// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

export module math;
export namespace math {
int add(int a, int b);
inline constexpr int answer = 42;
constexpr int twice(int x) { return 2 * x; }
template <class T> T sum(T a, T b) { return a + b; }
}
