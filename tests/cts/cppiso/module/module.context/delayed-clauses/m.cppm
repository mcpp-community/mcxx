// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

export module m;
constexpr int helper(int v) noexcept { return v * 2; }
struct Hidden { int k = 5; };
constexpr int K = 3;
export template <class T> requires requires { helper(T{}); } int direct(T v) { return helper(v); }
export template <class T> struct S {
  T v;
  int only() requires (sizeof(Hidden) == sizeof(T)) { return helper(1); }
  template <class U> int mt(U u) { return helper(u) + K; }
  friend int hidden_friend(const S& s) { return helper(s.v) + K; }
  virtual int virt() { return helper(10) + Hidden{}.k; }
  static int later;
  int arr[K] = {helper(1), K};
  enum E { e = helper(K) };
  int ne() noexcept(noexcept(helper(1)) && K == 3) { return noexcept(helper(T{})); }
  auto trail(int x) -> decltype(helper(x)) { return helper(x); }
  virtual ~S() = default;
};
template <class T> int S<T>::later = helper(K) + 1;
export template <class T = Hidden> int dflt() { return T{}.k; }
export template <class T> struct D : Hidden { int get() { return k + helper(K); } };
export template <class T> struct G { T v; int n = K; };
export template <class T> G(T) -> G<decltype(helper(T{}))>;
export constexpr int ce(int v) { return helper(v) + K; }
export template <int N = K> struct W { static constexpr int n = N + helper(N); };
