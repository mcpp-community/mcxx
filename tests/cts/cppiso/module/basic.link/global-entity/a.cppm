// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

export module a;
export extern "C++" {
struct Node;
int depth_of(const Node* n);
}
export inline bool same(const Node* x, const Node* y) { return x == y; }
