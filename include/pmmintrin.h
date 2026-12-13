#ifndef _STOGIR_PMMINTRIN_H
#define _STOGIR_PMMINTRIN_H
#include <emmintrin.h>

__STOGIR_BIN(__m128, _mm_hadd_ps, "haddps")
__STOGIR_BIN(__m128, _mm_hsub_ps, "hsubps")
__STOGIR_BIN(__m128, _mm_addsub_ps, "addsubps")
__STOGIR_BIN(__m128d, _mm_hadd_pd, "haddpd")
__STOGIR_BIN(__m128d, _mm_hsub_pd, "hsubpd")
__STOGIR_BIN(__m128d, _mm_addsub_pd, "addsubpd")
__STOGIR_UNARY(__m128, _mm_movehdup_ps, "movshdup", __m128)
__STOGIR_UNARY(__m128, _mm_moveldup_ps, "movsldup", __m128)
__STOGIR_UNARY(__m128d, _mm_movedup_pd, "movddup", __m128d)
__STOGIR_INTRIN __m128d _mm_loaddup_pd(const double *__p) { return _mm_set1_pd(*__p); }
#endif
