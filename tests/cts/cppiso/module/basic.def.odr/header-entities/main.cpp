// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

#include <cstdio>
import a;
import b;
int main() {
  int x = a_bump();
  int y = b_bump();
  int m = a_next();
  int n = b_next();
  a_slot() = 7;
  std::printf("%d %d %d %d %d %d %d\n", x, y, m, n, a_counter() == b_counter(), b_slot(), b_take(a_make()));
}
