// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

#include "internal.h"
struct internal_s { int next; };
static struct internal_s the_one;
int init(stream* s) {
    s->in = &the_one;
    s->in->next = 7;
    return s->in->next;
}
