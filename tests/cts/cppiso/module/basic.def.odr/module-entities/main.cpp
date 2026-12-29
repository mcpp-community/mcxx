// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

#include <cstdio>
import m;
import u;
int main() {
  int a = tick();
  int b = u_tick();
  int c = count<int>();
  int d = u_count();
  int e = C<int>{}.add();
  int f = u_add();
  V* p = make();
  int g = 0;
  try { boom(); } catch (const E& x) { g = x.code; }
  std::printf("%d %d %d %d %d %d %d %d %d %d %d\n", a, b, c, d, e, f, u_var() == &var, u_tv() == &tv<int>, u_is_w(p), p->f(), g + u_catch());
}
