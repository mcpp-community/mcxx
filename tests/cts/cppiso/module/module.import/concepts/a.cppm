// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

export module a;
export import :p;
export template <class T> concept Small = sizeof(T) == 1;
