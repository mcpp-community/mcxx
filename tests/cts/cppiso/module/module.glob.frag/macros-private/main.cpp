// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

import m;
#ifdef LEAK
#error macro leaked
#endif
int main() { return f(); }
