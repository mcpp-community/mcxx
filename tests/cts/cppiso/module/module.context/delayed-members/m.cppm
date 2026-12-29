// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

export module m;
int helper(int v) { return v * 2; }
struct Hidden { int k = 5; };
export template <class T> struct S {
  T v = helper(3);
  int f(int x = helper(4)) { return x + Hidden{}.k; }
  struct In { int g() { return helper(1); } };
  static constexpr int c = sizeof(Hidden);
};
export template <class T> constexpr int vt = sizeof(T) + sizeof(Hidden);
export template <class T> int ft(T x = T(helper(2))) { return x; }
export template <class T> using Al = decltype(helper(T{}));
export template <class T> concept HasHelper = requires { helper(T{}); };
export template <class T> requires HasHelper<T> int need() { return 1; }
export template <class T> struct P { static inline int made = helper(8); };
template <class T> struct P<T*> { int h() { return helper(9); } };
