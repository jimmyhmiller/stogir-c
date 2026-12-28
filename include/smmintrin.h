#ifndef _STOGIR_SMMINTRIN_H
#define _STOGIR_SMMINTRIN_H
#include <tmmintrin.h>

__STOGIR_PACKED(_mm_mullo_epi32, pmulld, __stogir_i32)
__STOGIR_PACKED(_mm_mul_epi32, pmuldq, __stogir_i32)
__STOGIR_PACKED(_mm_packus_epi32, packusdw, __stogir_i32)
__STOGIR_PACKED(_mm_cmpeq_epi64, pcmpeqq, __m128i)
__STOGIR_PACKED(_mm_max_epi8, pmaxsb, __stogir_i8)
__STOGIR_PACKED(_mm_min_epi8, pminsb, __stogir_i8)
__STOGIR_PACKED(_mm_max_epi32, pmaxsd, __stogir_i32)
__STOGIR_PACKED(_mm_min_epi32, pminsd, __stogir_i32)
__STOGIR_PACKED(_mm_min_epu16, pminuw, __stogir_i16)
__STOGIR_PACKED(_mm_max_epu16, pmaxuw, __stogir_i16)
__STOGIR_PACKED(_mm_min_epu32, pminud, __stogir_i32)
__STOGIR_PACKED(_mm_max_epu32, pmaxud, __stogir_i32)
__STOGIR_UNARY(__m128i, _mm_cvtepi8_epi16, "pmovsxbw", __m128i)
__STOGIR_UNARY(__m128i, _mm_cvtepi8_epi32, "pmovsxbd", __m128i)
__STOGIR_UNARY(__m128i, _mm_cvtepi8_epi64, "pmovsxbq", __m128i)
__STOGIR_UNARY(__m128i, _mm_cvtepi16_epi32, "pmovsxwd", __m128i)
__STOGIR_UNARY(__m128i, _mm_cvtepi16_epi64, "pmovsxwq", __m128i)
__STOGIR_UNARY(__m128i, _mm_cvtepi32_epi64, "pmovsxdq", __m128i)
__STOGIR_UNARY(__m128i, _mm_cvtepu8_epi16, "pmovzxbw", __m128i)
__STOGIR_UNARY(__m128i, _mm_cvtepu8_epi32, "pmovzxbd", __m128i)
__STOGIR_UNARY(__m128i, _mm_cvtepu8_epi64, "pmovzxbq", __m128i)
__STOGIR_UNARY(__m128i, _mm_cvtepu16_epi32, "pmovzxwd", __m128i)
__STOGIR_UNARY(__m128i, _mm_cvtepu16_epi64, "pmovzxwq", __m128i)
__STOGIR_UNARY(__m128i, _mm_cvtepu32_epi64, "pmovzxdq", __m128i)
#define _mm_blend_epi16(a, b, i) __STOGIR_BIN_IMM(__m128i, "pblendw", a, b, i)
#define _mm_blend_ps(a, b, i) __STOGIR_BIN_IMM(__m128, "blendps", a, b, i)
#define _mm_blend_pd(a, b, i) __STOGIR_BIN_IMM(__m128d, "blendpd", a, b, i)
#define _mm_dp_ps(a, b, i) __STOGIR_BIN_IMM(__m128, "dpps", a, b, i)
#define _mm_dp_pd(a, b, i) __STOGIR_BIN_IMM(__m128d, "dppd", a, b, i)
#define _mm_insert_ps(a, b, i) __STOGIR_BIN_IMM(__m128, "insertps", a, b, i)
#define _mm_extract_epi8(a, i) ((int)((__stogir_u8)(a))[(i) & 15])
#define _mm_extract_epi32(a, i) (((__stogir_i32)(a))[(i) & 3])
#define _mm_extract_epi64(a, i) (((__m128i)(a))[(i) & 1])
#define _mm_extract_ps(a, i) (((__stogir_i32)(a))[(i) & 3])
#define _mm_insert_epi8(a, b, i) __extension__ ({ \
    __stogir_i8 __v = (__stogir_i8)(a); __v[(i) & 15] = (b); (__m128i)__v; })
#define _mm_insert_epi32(a, b, i) __extension__ ({ \
    __stogir_i32 __v = (__stogir_i32)(a); __v[(i) & 3] = (b); (__m128i)__v; })
#define _mm_insert_epi64(a, b, i) __extension__ ({ \
    __m128i __v = (a); __v[(i) & 1] = (b); __v; })
__STOGIR_INTRIN __m128i _mm_blendv_epi8(__m128i __a, __m128i __b, __m128i __mask) {
    __m128i __m = _mm_cmplt_epi8(__mask, _mm_setzero_si128());
    return (__a & ~__m) | (__b & __m);
}
__STOGIR_INTRIN int _mm_testz_si128(__m128i __a, __m128i __b) {
    __m128i __x = __a & __b;
    return !(__x[0] | __x[1]);
}
__STOGIR_INTRIN int _mm_testc_si128(__m128i __a, __m128i __b) {
    return _mm_testz_si128(~__a, __b);
}
__STOGIR_INTRIN int _mm_testnzc_si128(__m128i __a, __m128i __b) {
    return !_mm_testz_si128(__a, __b) && !_mm_testc_si128(__a, __b);
}

#define _MM_FROUND_TO_NEAREST_INT 0
#define _MM_FROUND_TO_NEG_INF 1
#define _MM_FROUND_TO_POS_INF 2
#define _MM_FROUND_TO_ZERO 3
#define _MM_FROUND_CUR_DIRECTION 4
#define _MM_FROUND_RAISE_EXC 0
#define _MM_FROUND_NO_EXC 8
#define _mm_round_ps(a, n) __STOGIR_BIN_IMM(__m128, "roundps", _mm_setzero_ps(), a, n)
#define _mm_round_pd(a, n) __STOGIR_BIN_IMM(__m128d, "roundpd", _mm_setzero_pd(), a, n)
#define _mm_round_ss(a, b, n) __STOGIR_BIN_IMM(__m128, "roundss", a, b, n)
#define _mm_round_sd(a, b, n) __STOGIR_BIN_IMM(__m128d, "roundsd", a, b, n)
#define _mm_floor_ps(a) _mm_round_ps(a, _MM_FROUND_TO_NEG_INF)
#define _mm_floor_pd(a) _mm_round_pd(a, _MM_FROUND_TO_NEG_INF)
#define _mm_ceil_ps(a) _mm_round_ps(a, _MM_FROUND_TO_POS_INF)
#define _mm_ceil_pd(a) _mm_round_pd(a, _MM_FROUND_TO_POS_INF)
#endif
