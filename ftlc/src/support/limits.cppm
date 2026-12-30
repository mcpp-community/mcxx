// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

// The limit macros of <cstdint> and <climits> that FTLC uses, as constants: their users include no header for them.
export module ftlc.base:limits;

export {
inline constexpr __SIZE_TYPE__ SIZE_MAX = __SIZE_MAX__;
inline constexpr __INT16_TYPE__ INT16_MAX = __INT16_MAX__;
inline constexpr __INT16_TYPE__ INT16_MIN = -__INT16_MAX__ - 1;
inline constexpr __INT32_TYPE__ INT32_MAX = __INT32_MAX__;
inline constexpr __INT32_TYPE__ INT32_MIN = -__INT32_MAX__ - 1;
inline constexpr __UINT32_TYPE__ UINT32_MAX = __UINT32_MAX__;
inline constexpr __INT64_TYPE__ INT64_MAX = __INT64_MAX__;
inline constexpr __INT64_TYPE__ INT64_MIN = -__INT64_MAX__ - 1;
inline constexpr __UINT64_TYPE__ UINT64_MAX = __UINT64_MAX__;
inline constexpr long LONG_MIN = -__LONG_MAX__ - 1L;
}
