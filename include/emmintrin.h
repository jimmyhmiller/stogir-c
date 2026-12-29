#ifndef _STOGIR_EMMINTRIN_H
#define _STOGIR_EMMINTRIN_H
#include <xmmintrin.h>

typedef __STOGIR_VEC(double, 16) __m128d;
typedef __STOGIR_VEC(long long, 16) __m128i;
typedef __m128d __m128d_u __attribute__((__aligned__(1)));
typedef __m128i __m128i_u __attribute__((__aligned__(1)));

__STOGIR_INTRIN __m128i _mm_setzero_si128(void) { return (__m128i){0}; }
__STOGIR_INTRIN __m128i _mm_set_epi64x(long long __b, long long __a) {
    return (__m128i){__a, __b};
}
__STOGIR_INTRIN __m128i _mm_set1_epi64x(long long __a) { return (__m128i){__a, __a}; }
__STOGIR_INTRIN __m128i _mm_set_epi32(int __d, int __c, int __b, int __a) {
    return (__m128i)(__stogir_i32){__a, __b, __c, __d};
}
__STOGIR_INTRIN __m128i _mm_setr_epi32(int __a, int __b, int __c, int __d) {
    return (__m128i)(__stogir_i32){__a, __b, __c, __d};
}
__STOGIR_INTRIN __m128i _mm_set1_epi32(int __a) {
    return (__m128i)(__stogir_i32){__a, __a, __a, __a};
}
__STOGIR_INTRIN __m128i _mm_set_epi16(short __h, short __g, short __f, short __e,
                                      short __d, short __c, short __b, short __a) {
    return (__m128i)(__stogir_i16){__a, __b, __c, __d, __e, __f, __g, __h};
}
__STOGIR_INTRIN __m128i _mm_setr_epi16(short __a, short __b, short __c, short __d,
                                       short __e, short __f, short __g, short __h) {
    return (__m128i)(__stogir_i16){__a, __b, __c, __d, __e, __f, __g, __h};
}
__STOGIR_INTRIN __m128i _mm_set1_epi16(short __a) {
    return (__m128i)(__stogir_i16){__a, __a, __a, __a, __a, __a, __a, __a};
}
__STOGIR_INTRIN __m128i _mm_set_epi8(char __p, char __o, char __n, char __m,
                                     char __l, char __k, char __j, char __i,
                                     char __h, char __g, char __f, char __e,
                                     char __d, char __c, char __b, char __a) {
    return (__m128i)(__stogir_i8){__a, __b, __c, __d, __e, __f, __g, __h,
                                  __i, __j, __k, __l, __m, __n, __o, __p};
}
__STOGIR_INTRIN __m128i _mm_setr_epi8(char __a, char __b, char __c, char __d,
                                      char __e, char __f, char __g, char __h,
                                      char __i, char __j, char __k, char __l,
                                      char __m, char __n, char __o, char __p) {
    return (__m128i)(__stogir_i8){__a, __b, __c, __d, __e, __f, __g, __h,
                                  __i, __j, __k, __l, __m, __n, __o, __p};
}
__STOGIR_INTRIN __m128i _mm_set1_epi8(char __a) {
    return (__m128i)(__stogir_i8){__a, __a, __a, __a, __a, __a, __a, __a,
                                  __a, __a, __a, __a, __a, __a, __a, __a};
}
__STOGIR_INTRIN __m128i _mm_cvtsi32_si128(int __a) { return (__m128i){(unsigned)__a, 0}; }
__STOGIR_INTRIN __m128i _mm_cvtsi64_si128(long long __a) { return (__m128i){__a, 0}; }
__STOGIR_INTRIN int _mm_cvtsi128_si32(__m128i __x) { return ((__stogir_i32)__x)[0]; }
__STOGIR_INTRIN long long _mm_cvtsi128_si64(__m128i __x) { return __x[0]; }
__STOGIR_INTRIN __m128i _mm_load_si128(const __m128i *__p) { return *__p; }
__STOGIR_INTRIN void _mm_store_si128(__m128i *__p, __m128i __x) { *__p = __x; }
__STOGIR_INTRIN __m128i _mm_loadu_si128(const __m128i_u *__p) {
    __m128i __r;
    __builtin_memcpy(&__r, __p, 16);
    return __r;
}
__STOGIR_INTRIN void _mm_storeu_si128(__m128i_u *__p, __m128i __x) {
    __builtin_memcpy(__p, &__x, 16);
}
__STOGIR_INTRIN __m128i _mm_loadl_epi64(const __m128i_u *__p) {
    __m128i __r = {0};
    __builtin_memcpy(&__r, __p, 8);
    return __r;
}
__STOGIR_INTRIN void _mm_storel_epi64(__m128i_u *__p, __m128i __x) {
    __builtin_memcpy(__p, &__x, 8);
}
__STOGIR_INTRIN __m128i _mm_loadu_si32(const void *__p) {
    __m128i __r = {0};
    __builtin_memcpy(&__r, __p, 4);
    return __r;
}
__STOGIR_INTRIN void _mm_storeu_si32(void *__p, __m128i __x) { __builtin_memcpy(__p, &__x, 4); }
__STOGIR_INTRIN __m128i _mm_loadu_si64(const void *__p) { return _mm_loadl_epi64(__p); }
__STOGIR_INTRIN void _mm_storeu_si64(void *__p, __m128i __x) { _mm_storel_epi64(__p, __x); }

// Modulo lane arithmetic uses unsigned element types. Comparison masks
// have every bit set in lanes where the predicate is true.
#define __STOGIR_INT_OP(name, T, op) \
    __STOGIR_INTRIN __m128i name(__m128i __a, __m128i __b) { \
        return (__m128i)((T)__a op (T)__b); \
    }
__STOGIR_INT_OP(_mm_add_epi8, __stogir_u8, +)
__STOGIR_INT_OP(_mm_add_epi16, __stogir_u16, +)
__STOGIR_INT_OP(_mm_add_epi32, __stogir_u32, +)
__STOGIR_INT_OP(_mm_add_epi64, __stogir_u64, +)
__STOGIR_INT_OP(_mm_sub_epi8, __stogir_u8, -)
__STOGIR_INT_OP(_mm_sub_epi16, __stogir_u16, -)
__STOGIR_INT_OP(_mm_sub_epi32, __stogir_u32, -)
__STOGIR_INT_OP(_mm_sub_epi64, __stogir_u64, -)
__STOGIR_INT_OP(_mm_mullo_epi16, __stogir_u16, *)
__STOGIR_INT_OP(_mm_cmpeq_epi8, __stogir_i8, ==)
__STOGIR_INT_OP(_mm_cmpeq_epi16, __stogir_i16, ==)
__STOGIR_INT_OP(_mm_cmpeq_epi32, __stogir_i32, ==)
__STOGIR_INT_OP(_mm_cmpgt_epi8, __stogir_i8, >)
__STOGIR_INT_OP(_mm_cmpgt_epi16, __stogir_i16, >)
__STOGIR_INT_OP(_mm_cmpgt_epi32, __stogir_i32, >)
__STOGIR_INT_OP(_mm_cmplt_epi8, __stogir_i8, <)
__STOGIR_INT_OP(_mm_cmplt_epi16, __stogir_i16, <)
__STOGIR_INT_OP(_mm_cmplt_epi32, __stogir_i32, <)
__STOGIR_INT_OP(_mm_and_si128, __m128i, &)
__STOGIR_INT_OP(_mm_or_si128, __m128i, |)
__STOGIR_INT_OP(_mm_xor_si128, __m128i, ^)
#undef __STOGIR_INT_OP
__STOGIR_INTRIN __m128i _mm_andnot_si128(__m128i __a, __m128i __b) { return ~__a & __b; }
__STOGIR_INTRIN int _mm_movemask_epi8(__m128i __x) {
#if __has_builtin(__builtin_ia32_pmovmskb128)
    return __builtin_ia32_pmovmskb128((__stogir_i8)__x);
#else
    int __r;
    __asm__("pmovmskb %1,%0" : "=r"(__r) : "x"(__x));
    return __r;
#endif
}
__STOGIR_PACKED(_mm_adds_epi8, paddsb, __stogir_i8)
__STOGIR_PACKED(_mm_adds_epi16, paddsw, __stogir_i16)
__STOGIR_PACKED(_mm_adds_epu8, paddusb, __stogir_i8)
__STOGIR_PACKED(_mm_adds_epu16, paddusw, __stogir_i16)
__STOGIR_PACKED(_mm_subs_epi8, psubsb, __stogir_i8)
__STOGIR_PACKED(_mm_subs_epi16, psubsw, __stogir_i16)
__STOGIR_PACKED(_mm_subs_epu8, psubusb, __stogir_i8)
__STOGIR_PACKED(_mm_subs_epu16, psubusw, __stogir_i16)
__STOGIR_PACKED(_mm_mulhi_epi16, pmulhw, __stogir_i16)
__STOGIR_PACKED(_mm_mulhi_epu16, pmulhuw, __stogir_i16)
#if __has_builtin(__builtin_ia32_pmuludq128)
__STOGIR_INTRIN __m128i _mm_mul_epu32(__m128i __a, __m128i __b) {
    return __builtin_ia32_pmuludq128((__stogir_i32)__a, (__stogir_i32)__b);
}
#else
__STOGIR_BIN(__m128i, _mm_mul_epu32, "pmuludq")
#endif
__STOGIR_PACKED(_mm_madd_epi16, pmaddwd, __stogir_i16)
__STOGIR_PACKED(_mm_avg_epu8, pavgb, __stogir_i8)
__STOGIR_PACKED(_mm_avg_epu16, pavgw, __stogir_i16)
__STOGIR_PACKED(_mm_sad_epu8, psadbw, __stogir_i8)
__STOGIR_PACKED(_mm_min_epu8, pminub, __stogir_i8)
__STOGIR_PACKED(_mm_max_epu8, pmaxub, __stogir_i8)
__STOGIR_PACKED(_mm_min_epi16, pminsw, __stogir_i16)
__STOGIR_PACKED(_mm_max_epi16, pmaxsw, __stogir_i16)
__STOGIR_PACKED(_mm_packs_epi16, packsswb, __stogir_i16)
__STOGIR_PACKED(_mm_packs_epi32, packssdw, __stogir_i32)
__STOGIR_PACKED(_mm_packus_epi16, packuswb, __stogir_i16)
__STOGIR_PACKED(_mm_unpacklo_epi8, punpcklbw, __stogir_i8)
__STOGIR_PACKED(_mm_unpacklo_epi16, punpcklwd, __stogir_i16)
__STOGIR_PACKED(_mm_unpacklo_epi32, punpckldq, __stogir_i32)
__STOGIR_PACKED(_mm_unpacklo_epi64, punpcklqdq, __m128i)
__STOGIR_PACKED(_mm_unpackhi_epi8, punpckhbw, __stogir_i8)
__STOGIR_PACKED(_mm_unpackhi_epi16, punpckhwd, __stogir_i16)
__STOGIR_PACKED(_mm_unpackhi_epi32, punpckhdq, __stogir_i32)
__STOGIR_PACKED(_mm_unpackhi_epi64, punpckhqdq, __m128i)
__STOGIR_PACKED(_mm_sll_epi16, psllw, __stogir_i16)
__STOGIR_PACKED(_mm_sll_epi32, pslld, __stogir_i32)
__STOGIR_PACKED(_mm_sll_epi64, psllq, __m128i)
__STOGIR_PACKED(_mm_srl_epi16, psrlw, __stogir_i16)
__STOGIR_PACKED(_mm_srl_epi32, psrld, __stogir_i32)
__STOGIR_PACKED(_mm_srl_epi64, psrlq, __m128i)
__STOGIR_PACKED(_mm_sra_epi16, psraw, __stogir_i16)
__STOGIR_PACKED(_mm_sra_epi32, psrad, __stogir_i32)
__STOGIR_INTRIN __m128i _mm_slli_epi16(__m128i __a, int __n) {
    return _mm_sll_epi16(__a, _mm_cvtsi32_si128(__n));
}
__STOGIR_INTRIN __m128i _mm_slli_epi32(__m128i __a, int __n) {
    return _mm_sll_epi32(__a, _mm_cvtsi32_si128(__n));
}
__STOGIR_INTRIN __m128i _mm_slli_epi64(__m128i __a, int __n) {
#if __has_builtin(__builtin_ia32_psllqi128)
    return __builtin_ia32_psllqi128(__a, __n);
#else
    return _mm_sll_epi64(__a, _mm_cvtsi32_si128(__n));
#endif
}
__STOGIR_INTRIN __m128i _mm_srli_epi16(__m128i __a, int __n) {
    return _mm_srl_epi16(__a, _mm_cvtsi32_si128(__n));
}
__STOGIR_INTRIN __m128i _mm_srli_epi32(__m128i __a, int __n) {
    return _mm_srl_epi32(__a, _mm_cvtsi32_si128(__n));
}
__STOGIR_INTRIN __m128i _mm_srli_epi64(__m128i __a, int __n) {
#if __has_builtin(__builtin_ia32_psrlqi128)
    return __builtin_ia32_psrlqi128(__a, __n);
#else
    return _mm_srl_epi64(__a, _mm_cvtsi32_si128(__n));
#endif
}
__STOGIR_INTRIN __m128i _mm_srai_epi16(__m128i __a, int __n) {
    return _mm_sra_epi16(__a, _mm_cvtsi32_si128(__n));
}
__STOGIR_INTRIN __m128i _mm_srai_epi32(__m128i __a, int __n) {
    return _mm_sra_epi32(__a, _mm_cvtsi32_si128(__n));
}
#define _mm_slli_si128(a, n) __STOGIR_IMM(__m128i, "pslldq", a, n)
#define _mm_srli_si128(a, n) __STOGIR_IMM(__m128i, "psrldq", a, n)
#define _mm_bslli_si128(a, n) _mm_slli_si128(a, n)
#define _mm_bsrli_si128(a, n) _mm_srli_si128(a, n)
#if __has_builtin(__builtin_ia32_pshufd)
#define _mm_shuffle_epi32(a, n) ((__m128i)__builtin_ia32_pshufd((__stogir_i32)(a), (int)(n)))
#else
#define _mm_shuffle_epi32(a, n) __STOGIR_BIN_IMM(__m128i, "pshufd", _mm_setzero_si128(), a, n)
#endif
#define _mm_shufflelo_epi16(a, n) __STOGIR_BIN_IMM(__m128i, "pshuflw", _mm_setzero_si128(), a, n)
#define _mm_shufflehi_epi16(a, n) __STOGIR_BIN_IMM(__m128i, "pshufhw", _mm_setzero_si128(), a, n)
#define _mm_extract_epi16(a, i) ((int)((__stogir_u16)(a))[(i) & 7])
#define _mm_insert_epi16(a, b, i) __extension__ ({ \
    __stogir_i16 __v = (__stogir_i16)(a); __v[(i) & 7] = (b); (__m128i)__v; })

__STOGIR_INTRIN __m128d _mm_setzero_pd(void) { return (__m128d){0}; }
__STOGIR_INTRIN __m128d _mm_set_pd(double __b, double __a) { return (__m128d){__a, __b}; }
__STOGIR_INTRIN __m128d _mm_setr_pd(double __a, double __b) { return (__m128d){__a, __b}; }
__STOGIR_INTRIN __m128d _mm_set_sd(double __x) { return (__m128d){__x}; }
__STOGIR_INTRIN __m128d _mm_set1_pd(double __x) { return (__m128d){__x, __x}; }
__STOGIR_INTRIN __m128d _mm_set_pd1(double __x) { return _mm_set1_pd(__x); }
__STOGIR_INTRIN __m128d _mm_load_pd(const double *__p) { return *(const __m128d *)__p; }
__STOGIR_INTRIN __m128d _mm_loadu_pd(const double *__p) {
    __m128d __r;
    __builtin_memcpy(&__r, __p, 16);
    return __r;
}
__STOGIR_INTRIN __m128d _mm_load_sd(const double *__p) { return _mm_set_sd(*__p); }
__STOGIR_INTRIN __m128d _mm_load1_pd(const double *__p) { return _mm_set1_pd(*__p); }
__STOGIR_INTRIN void _mm_store_pd(double *__p, __m128d __x) { *(__m128d *)__p = __x; }
__STOGIR_INTRIN void _mm_storeu_pd(double *__p, __m128d __x) { __builtin_memcpy(__p, &__x, 16); }
__STOGIR_INTRIN void _mm_store_sd(double *__p, __m128d __x) { *__p = __x[0]; }
__STOGIR_INTRIN double _mm_cvtsd_f64(__m128d __a) { return __a[0]; }
__STOGIR_INTRIN __m128d _mm_add_pd(__m128d __a, __m128d __b) { return __a + __b; }
__STOGIR_INTRIN __m128d _mm_sub_pd(__m128d __a, __m128d __b) { return __a - __b; }
__STOGIR_INTRIN __m128d _mm_mul_pd(__m128d __a, __m128d __b) { return __a * __b; }
__STOGIR_INTRIN __m128d _mm_div_pd(__m128d __a, __m128d __b) { return __a / __b; }
__STOGIR_BIN(__m128d, _mm_add_sd, "addsd")
__STOGIR_BIN(__m128d, _mm_sub_sd, "subsd")
__STOGIR_BIN(__m128d, _mm_mul_sd, "mulsd")
__STOGIR_BIN(__m128d, _mm_div_sd, "divsd")
__STOGIR_BIN(__m128d, _mm_sqrt_sd, "sqrtsd")
__STOGIR_BIN(__m128d, _mm_min_sd, "minsd")
__STOGIR_BIN(__m128d, _mm_max_sd, "maxsd")
__STOGIR_BIN(__m128d, _mm_min_pd, "minpd")
__STOGIR_BIN(__m128d, _mm_max_pd, "maxpd")
__STOGIR_BIN(__m128d, _mm_and_pd, "andpd")
__STOGIR_BIN(__m128d, _mm_andnot_pd, "andnpd")
__STOGIR_BIN(__m128d, _mm_or_pd, "orpd")
__STOGIR_BIN(__m128d, _mm_xor_pd, "xorpd")
__STOGIR_BIN(__m128d, _mm_cmpeq_pd, "cmpeqpd")
__STOGIR_BIN(__m128d, _mm_cmpneq_pd, "cmpneqpd")
__STOGIR_BIN(__m128d, _mm_cmplt_pd, "cmpltpd")
__STOGIR_BIN(__m128d, _mm_cmple_pd, "cmplepd")
__STOGIR_BIN(__m128d, _mm_cmpord_pd, "cmpordpd")
__STOGIR_BIN(__m128d, _mm_cmpunord_pd, "cmpunordpd")
__STOGIR_BIN(__m128d, _mm_unpacklo_pd, "unpcklpd")
__STOGIR_BIN(__m128d, _mm_unpackhi_pd, "unpckhpd")
__STOGIR_BIN(__m128d, _mm_move_sd, "movsd")
__STOGIR_UNARY(__m128d, _mm_sqrt_pd, "sqrtpd", __m128d)
__STOGIR_INTRIN __m128d _mm_cmpgt_pd(__m128d __a, __m128d __b) { return _mm_cmplt_pd(__b, __a); }
__STOGIR_INTRIN __m128d _mm_cmpge_pd(__m128d __a, __m128d __b) { return _mm_cmple_pd(__b, __a); }
#define _mm_shuffle_pd(a, b, i) __STOGIR_BIN_IMM(__m128d, "shufpd", a, b, i)
__STOGIR_INTRIN int _mm_movemask_pd(__m128d __x) {
    int __r;
    __asm__("movmskpd %1,%0" : "=r"(__r) : "x"(__x));
    return __r;
}
__STOGIR_UNARY(__m128, _mm_cvtepi32_ps, "cvtdq2ps", __m128i)
__STOGIR_UNARY(__m128i, _mm_cvtps_epi32, "cvtps2dq", __m128)
__STOGIR_UNARY(__m128i, _mm_cvttps_epi32, "cvttps2dq", __m128)
__STOGIR_UNARY(__m128d, _mm_cvtepi32_pd, "cvtdq2pd", __m128i)
__STOGIR_UNARY(__m128i, _mm_cvtpd_epi32, "cvtpd2dq", __m128d)
__STOGIR_UNARY(__m128i, _mm_cvttpd_epi32, "cvttpd2dq", __m128d)
__STOGIR_UNARY(__m128d, _mm_cvtps_pd, "cvtps2pd", __m128)
__STOGIR_UNARY(__m128, _mm_cvtpd_ps, "cvtpd2ps", __m128d)
__STOGIR_INTRIN __m128 _mm_castpd_ps(__m128d __a) { return (__m128)__a; }
__STOGIR_INTRIN __m128 _mm_castsi128_ps(__m128i __a) { return (__m128)__a; }
__STOGIR_INTRIN __m128d _mm_castps_pd(__m128 __a) { return (__m128d)__a; }
__STOGIR_INTRIN __m128d _mm_castsi128_pd(__m128i __a) { return (__m128d)__a; }
__STOGIR_INTRIN __m128i _mm_castps_si128(__m128 __a) { return (__m128i)__a; }
__STOGIR_INTRIN __m128i _mm_castpd_si128(__m128d __a) { return (__m128i)__a; }
__STOGIR_INTRIN void _mm_lfence(void) { __asm__ __volatile__("lfence" : : : "memory"); }
__STOGIR_INTRIN void _mm_mfence(void) { __asm__ __volatile__("mfence" : : : "memory"); }
#endif
