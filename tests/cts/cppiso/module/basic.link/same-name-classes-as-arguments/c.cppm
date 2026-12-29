// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

export module c;
export template <class T> struct Box { T v{}; int size() { return sizeof(T); } };
export template <class T> int which(T t) { return t.id(); }
