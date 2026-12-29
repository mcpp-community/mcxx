// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

export module m;
template <class T> struct Box { T v; };
template <class T> Box(T) -> Box<char>;
export template <class T> int stored() {
    Box box{T{}};
    return sizeof(box.v);
}
