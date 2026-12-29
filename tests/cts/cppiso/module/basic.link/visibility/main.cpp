// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

#include <cstdio>
import diag;
int main() {
    detail::Note note;
    std::printf("%d\n", view::visit(&note, [](int bias) { return bias + check({40}); }) + twice(+scale::Base) - scale::Unit - scale::Unit);
}
