#ifndef _STOGIR_TMMINTRIN_H
#define _STOGIR_TMMINTRIN_H
#include <pmmintrin.h>

__STOGIR_PACKED(_mm_hadd_epi16, phaddw, __stogir_i16)
__STOGIR_PACKED(_mm_hadd_epi32, phaddd, __stogir_i32)
__STOGIR_PACKED(_mm_hadds_epi16, phaddsw, __stogir_i16)
__STOGIR_PACKED(_mm_hsub_epi16, phsubw, __stogir_i16)
__STOGIR_PACKED(_mm_hsub_epi32, phsubd, __stogir_i32)
__STOGIR_PACKED(_mm_hsubs_epi16, phsubsw, __stogir_i16)
__STOGIR_PACKED(_mm_maddubs_epi16, pmaddubsw, __stogir_i8)
__STOGIR_PACKED(_mm_mulhrs_epi16, pmulhrsw, __stogir_i16)
__STOGIR_PACKED(_mm_shuffle_epi8, pshufb, __stogir_i8)
__STOGIR_PACKED(_mm_sign_epi8, psignb, __stogir_i8)
__STOGIR_PACKED(_mm_sign_epi16, psignw, __stogir_i16)
__STOGIR_PACKED(_mm_sign_epi32, psignd, __stogir_i32)
__STOGIR_UNARY(__m128i, _mm_abs_epi8, "pabsb", __m128i)
__STOGIR_UNARY(__m128i, _mm_abs_epi16, "pabsw", __m128i)
__STOGIR_UNARY(__m128i, _mm_abs_epi32, "pabsd", __m128i)
#define _mm_alignr_epi8(a, b, i) __STOGIR_BIN_IMM(__m128i, "palignr", a, b, i)
#endif
