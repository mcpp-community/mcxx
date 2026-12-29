// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

#include <cstdio>
import m;
int f(int) { return 100; }
int count = 200;
int h() { return 300; }
namespace api { int use() { return h(); } }
int main() {
  api::S<int> s;
  std::printf("%d %d %d %d %d %d %d\n", api::g(1), s.get(), api::inside(), len(0), f(0) + count, api::use(), h());
}
