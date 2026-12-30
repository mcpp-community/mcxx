// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

import std;
extern "C" int puts(const char*);
using std::printf;
int main() {
  ::puts("puts");
  ::printf("printf\n");
}
