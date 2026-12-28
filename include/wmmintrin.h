#ifndef _STOGIR_WMMINTRIN_H
#define _STOGIR_WMMINTRIN_H
#include <emmintrin.h>

#define _mm_clmulepi64_si128(a, b, i) __STOGIR_BIN_IMM(__m128i, "pclmulqdq", a, b, i)
#endif
