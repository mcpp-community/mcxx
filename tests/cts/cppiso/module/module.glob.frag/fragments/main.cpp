// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

#include <cstdio>
import app.log;
#ifdef LOCAL_LIMIT
#error macros must not cross module boundaries
#endif
int main() {
    line("modules");
    std::printf("%d\n", clipped("ab"));
}
