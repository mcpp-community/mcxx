// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

module;
template <class T> concept Byte = sizeof(T) == 1;
export module m;
export template <class T> int f(T) { return Byte<T>; }
