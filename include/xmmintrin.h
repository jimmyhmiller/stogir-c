#ifndef _STOGIR_XMMINTRIN_H
#define _STOGIR_XMMINTRIN_H
#include <__stogir_x86.h>

typedef __STOGIR_VEC(float, 16) __m128;
typedef __m128 __m128_u __attribute__((__aligned__(1)));

#define _MM_SHUFFLE(z, y, x, w) (((z) << 6) | ((y) << 4) | ((x) << 2) | (w))

__STOGIR_INTRIN __m128 _mm_setzero_ps(void) { return (__m128){0}; }
__STOGIR_INTRIN __m128 _mm_set_ss(float __x) { return (__m128){__x}; }
__STOGIR_INTRIN __m128 _mm_set1_ps(float __x) { return (__m128){__x, __x, __x, __x}; }
__STOGIR_INTRIN __m128 _mm_set_ps1(float __x) { return _mm_set1_ps(__x); }
__STOGIR_INTRIN __m128 _mm_set_ps(float __d, float __c, float __b, float __a) {
    return (__m128){__a, __b, __c, __d};
}
__STOGIR_INTRIN __m128 _mm_setr_ps(float __a, float __b, float __c, float __d) {
    return (__m128){__a, __b, __c, __d};
}
__STOGIR_INTRIN __m128 _mm_load_ps(const float *__p) { return *(const __m128 *)__p; }
__STOGIR_INTRIN __m128 _mm_loadu_ps(const float *__p) {
    __m128 __r;
    __builtin_memcpy(&__r, __p, 16);
    return __r;
}
__STOGIR_INTRIN __m128 _mm_load_ss(const float *__p) { return _mm_set_ss(*__p); }
__STOGIR_INTRIN __m128 _mm_load1_ps(const float *__p) { return _mm_set1_ps(*__p); }
__STOGIR_INTRIN __m128 _mm_load_ps1(const float *__p) { return _mm_load1_ps(__p); }
__STOGIR_INTRIN void _mm_store_ps(float *__p, __m128 __x) { *(__m128 *)__p = __x; }
__STOGIR_INTRIN void _mm_storeu_ps(float *__p, __m128 __x) { __builtin_memcpy(__p, &__x, 16); }
__STOGIR_INTRIN void _mm_store_ss(float *__p, __m128 __x) { *__p = __x[0]; }
__STOGIR_INTRIN float _mm_cvtss_f32(__m128 __a) { return __a[0]; }
__STOGIR_INTRIN __m128 _mm_add_ps(__m128 __a, __m128 __b) { return __a + __b; }
__STOGIR_INTRIN __m128 _mm_sub_ps(__m128 __a, __m128 __b) { return __a - __b; }
__STOGIR_INTRIN __m128 _mm_mul_ps(__m128 __a, __m128 __b) { return __a * __b; }
__STOGIR_INTRIN __m128 _mm_div_ps(__m128 __a, __m128 __b) { return __a / __b; }
__STOGIR_INTRIN __m128 _mm_and_ps(__m128 __a, __m128 __b) {
    return (__m128)((__stogir_u32)__a & (__stogir_u32)__b);
}
__STOGIR_INTRIN __m128 _mm_andnot_ps(__m128 __a, __m128 __b) {
    return (__m128)(~(__stogir_u32)__a & (__stogir_u32)__b);
}
__STOGIR_INTRIN __m128 _mm_or_ps(__m128 __a, __m128 __b) {
    return (__m128)((__stogir_u32)__a | (__stogir_u32)__b);
}
__STOGIR_INTRIN __m128 _mm_xor_ps(__m128 __a, __m128 __b) {
    return (__m128)((__stogir_u32)__a ^ (__stogir_u32)__b);
}
__STOGIR_BIN(__m128, _mm_add_ss, "addss")
__STOGIR_BIN(__m128, _mm_sub_ss, "subss")
__STOGIR_BIN(__m128, _mm_mul_ss, "mulss")
__STOGIR_BIN(__m128, _mm_div_ss, "divss")
__STOGIR_BIN(__m128, _mm_max_ss, "maxss")
__STOGIR_BIN(__m128, _mm_min_ss, "minss")
__STOGIR_BIN(__m128, _mm_max_ps, "maxps")
__STOGIR_BIN(__m128, _mm_min_ps, "minps")
__STOGIR_UNARY(__m128, _mm_sqrt_ps, "sqrtps", __m128)
__STOGIR_UNARY(__m128, _mm_rsqrt_ps, "rsqrtps", __m128)
__STOGIR_UNARY(__m128, _mm_rcp_ps, "rcpps", __m128)
__STOGIR_INTRIN __m128 _mm_sqrt_ss(__m128 __a) {
    __asm__("sqrtss %0,%0" : "+x"(__a));
    return __a;
}
__STOGIR_BIN(__m128, _mm_cmpeq_ps, "cmpeqps")
__STOGIR_BIN(__m128, _mm_cmpneq_ps, "cmpneqps")
__STOGIR_BIN(__m128, _mm_cmplt_ps, "cmpltps")
__STOGIR_BIN(__m128, _mm_cmple_ps, "cmpleps")
__STOGIR_BIN(__m128, _mm_cmpord_ps, "cmpordps")
__STOGIR_BIN(__m128, _mm_cmpunord_ps, "cmpunordps")
__STOGIR_INTRIN __m128 _mm_cmpgt_ps(__m128 __a, __m128 __b) { return _mm_cmplt_ps(__b, __a); }
__STOGIR_INTRIN __m128 _mm_cmpge_ps(__m128 __a, __m128 __b) { return _mm_cmple_ps(__b, __a); }
__STOGIR_BIN(__m128, _mm_unpacklo_ps, "unpcklps")
__STOGIR_BIN(__m128, _mm_unpackhi_ps, "unpckhps")
__STOGIR_BIN(__m128, _mm_movehl_ps, "movhlps")
__STOGIR_BIN(__m128, _mm_movelh_ps, "movlhps")
__STOGIR_BIN(__m128, _mm_move_ss, "movss")
#define _mm_shuffle_ps(a, b, i) __STOGIR_BIN_IMM(__m128, "shufps", a, b, i)
__STOGIR_INTRIN int _mm_movemask_ps(__m128 __a) {
    int __r;
    __asm__("movmskps %1,%0" : "=r"(__r) : "x"(__a));
    return __r;
}
__STOGIR_INTRIN int _mm_cvtss_si32(__m128 __a) {
#if __has_builtin(__builtin_ia32_cvtss2si)
    return __builtin_ia32_cvtss2si(__a);
#else
    int __r;
    __asm__("cvtss2si %1,%0" : "=r"(__r) : "x"(__a));
    return __r;
#endif
}
__STOGIR_INTRIN int _mm_cvttss_si32(__m128 __a) {
#if __has_builtin(__builtin_ia32_cvttss2si)
    return __builtin_ia32_cvttss2si(__a);
#else
    int __r;
    __asm__("cvttss2si %1,%0" : "=r"(__r) : "x"(__a));
    return __r;
#endif
}
__STOGIR_INTRIN int _mm_cvt_ss2si(__m128 __a) { return _mm_cvtss_si32(__a); }
__STOGIR_INTRIN int _mm_cvtt_ss2si(__m128 __a) { return _mm_cvttss_si32(__a); }
__STOGIR_INTRIN unsigned _mm_getcsr(void) {
    unsigned __r;
    __asm__ __volatile__("stmxcsr %0" : "=m"(__r));
    return __r;
}
__STOGIR_INTRIN void _mm_setcsr(unsigned __x) {
    __asm__ __volatile__("ldmxcsr %0" : : "m"(__x) : "memory");
}
__STOGIR_INTRIN void _mm_sfence(void) { __asm__ __volatile__("sfence" : : : "memory"); }
__STOGIR_INTRIN void _mm_pause(void) { __asm__ __volatile__("pause" : : : "memory"); }

#define _MM_ROUND_MASK 0x6000
#define _MM_ROUND_NEAREST 0x0000
#define _MM_ROUND_DOWN 0x2000
#define _MM_ROUND_UP 0x4000
#define _MM_ROUND_TOWARD_ZERO 0x6000
#define _MM_FLUSH_ZERO_MASK 0x8000
#define _MM_FLUSH_ZERO_ON 0x8000
#define _MM_FLUSH_ZERO_OFF 0
#define _MM_GET_ROUNDING_MODE() (_mm_getcsr() & _MM_ROUND_MASK)
#define _MM_SET_ROUNDING_MODE(x) _mm_setcsr((_mm_getcsr() & ~_MM_ROUND_MASK) | (x))
#define _MM_GET_FLUSH_ZERO_MODE() (_mm_getcsr() & _MM_FLUSH_ZERO_MASK)
#define _MM_SET_FLUSH_ZERO_MODE(x) _mm_setcsr((_mm_getcsr() & ~_MM_FLUSH_ZERO_MASK) | (x))
#define _MM_HINT_NTA 0
#define _MM_HINT_T2 1
#define _MM_HINT_T1 2
#define _MM_HINT_T0 3
#define _mm_prefetch(p, hint) __builtin_prefetch((p), 0, (hint))
#endif
