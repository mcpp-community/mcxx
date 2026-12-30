// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

export module b;
export extern "C++" {
struct Node { int depth; };
int depth_of(const Node* n) { return n->depth; }
}
