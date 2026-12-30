// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

module;
#include "internal.h"
export module m;
export using ::stream;
export using ::internal_s;
export using ::internal;
export int call() {
    stream s = {};
    return init(&s);
}
