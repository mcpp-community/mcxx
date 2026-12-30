// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

export module m;
import std;
export int value();
export int missing(std::string_view s) { return s.find('x') == std::string_view::npos ? 1 : 0; }
