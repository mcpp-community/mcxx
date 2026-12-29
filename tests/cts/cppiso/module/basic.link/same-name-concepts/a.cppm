// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

export module a;
template <class T> concept Pick = sizeof(T) == 1;
export template <class T> int fa(T) { if constexpr (Pick<T>) return 1; else return 2; }
