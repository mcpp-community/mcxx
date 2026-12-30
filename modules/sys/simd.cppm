// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

// ftlc.sys:simd: the SSE2 operations FTLC uses. Clang's intrinsics have internal linkage, so they cannot be exported:
// each has a function of its name in Ftl.
module;

#if defined(__x86_64__)
#include <emmintrin.h>
#endif

export module ftlc.sys:simd;

#if defined(__x86_64__)
export using ::__m128i;

export namespace Ftl {
inline __m128i _mm_setzero_si128() { return ::_mm_setzero_si128(); }
inline __m128i _mm_set1_epi8(char c) { return ::_mm_set1_epi8(c); }
inline __m128i _mm_loadu_si128(const __m128i* p) { return ::_mm_loadu_si128(p); }
inline void _mm_storeu_si128(__m128i* p, __m128i a) { ::_mm_storeu_si128(p, a); }
inline __m128i _mm_set_epi32(int d, int c, int b, int a) { return ::_mm_set_epi32(d, c, b, a); }
inline __m128i _mm_cvtsi32_si128(int v) { return ::_mm_cvtsi32_si128(v); }
inline __m128i _mm_cmpeq_epi8(__m128i a, __m128i b) { return ::_mm_cmpeq_epi8(a, b); }
inline __m128i _mm_cmpgt_epi8(__m128i a, __m128i b) { return ::_mm_cmpgt_epi8(a, b); }
inline __m128i _mm_or_si128(__m128i a, __m128i b) { return ::_mm_or_si128(a, b); }
inline __m128i _mm_and_si128(__m128i a, __m128i b) { return ::_mm_and_si128(a, b); }
inline __m128i _mm_andnot_si128(__m128i a, __m128i b) { return ::_mm_andnot_si128(a, b); }
inline __m128i _mm_add_epi8(__m128i a, __m128i b) { return ::_mm_add_epi8(a, b); }
inline __m128i _mm_add_epi64(__m128i a, __m128i b) { return ::_mm_add_epi64(a, b); }
inline __m128i _mm_sub_epi8(__m128i a, __m128i b) { return ::_mm_sub_epi8(a, b); }
inline __m128i _mm_sad_epu8(__m128i a, __m128i b) { return ::_mm_sad_epu8(a, b); }
inline __m128i _mm_unpackhi_epi64(__m128i a, __m128i b) { return ::_mm_unpackhi_epi64(a, b); }
inline int _mm_movemask_epi8(__m128i a) { return ::_mm_movemask_epi8(a); }
inline int _mm_cvtsi128_si32(__m128i a) { return ::_mm_cvtsi128_si32(a); }
inline long long _mm_cvtsi128_si64(__m128i a) { return ::_mm_cvtsi128_si64(a); }
// The lane must be a constant, so it is a template argument.
template <int N>
inline int extract_epi16(__m128i a) { return _mm_extract_epi16(a, N); }
}  // namespace Ftl
#endif
