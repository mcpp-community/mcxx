// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

export module keys;
export namespace lib::cfg {
inline constexpr int epoch = 4;
inline constexpr int sizes[] = {1, 2};
struct Key { int n; };
enum class Tier { low, high };
}
