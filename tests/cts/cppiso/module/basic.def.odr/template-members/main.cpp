// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

#include <cstdio>
import m;
import u;
int main() {
  int a = u_use();
  auto s = wrap(2);
  long b = s.as<long>();
  int c = S<int>::hits;
  S<bool> t{true};
  std::printf("%d %ld %d %d %d %d %d\n", a, b, c, t.get(), s == wrap(2), size_of(1), size_of(1.0));
}
