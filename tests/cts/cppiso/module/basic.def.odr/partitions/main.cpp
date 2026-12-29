// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

#include <cstdio>
#include "h.h"
import m;
int main() {
  int a = p_bump();
  int b = q_bump();
  int c = impl_bump();
  int d = bump();
  int e = p_slot<long>();
  int f = q_slot<long>();
  int g = static_cast<int>(++slot<long>());
  std::printf("%d %d %d %d %d %d %d\n", a, b, c, d, e, f, g);
}
