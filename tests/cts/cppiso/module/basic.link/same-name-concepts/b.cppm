// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

export module b;
template <class T> concept Pick = sizeof(T) == 4;
export template <class T> int fb(T) { if constexpr (Pick<T>) return 10; else return 20; }
