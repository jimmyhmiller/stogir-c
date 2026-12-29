#ifndef _STOGIR_AVXINTRIN_H
#define _STOGIR_AVXINTRIN_H
#include <nmmintrin.h>

typedef __STOGIR_VEC(float, 32) __m256;
typedef __STOGIR_VEC(double, 32) __m256d;
typedef __STOGIR_VEC(long long, 32) __m256i;
typedef __m256 __m256_u __attribute__((__aligned__(1)));
typedef __m256d __m256d_u __attribute__((__aligned__(1)));
typedef __m256i __m256i_u __attribute__((__aligned__(1)));

// The vector type is also the ABI type. Accessing halves through a union
// lets lane-local operations reuse the 128-bit definitions. The backend
// can pair adjacent operations without materializing the union in memory.
typedef union { __m256i whole; __m128i half[2]; } __stogir_halves;
__STOGIR_INTRIN __m256i _mm256_set_m128i(__m128i __hi, __m128i __lo) {
    __stogir_halves __r;
    __r.half[0] = __lo;
    __r.half[1] = __hi;
    return __r.whole;
}
__STOGIR_INTRIN __m256i _mm256_setr_m128i(__m128i __lo, __m128i __hi) {
    return _mm256_set_m128i(__hi, __lo);
}
__STOGIR_INTRIN __m128i _mm256_extractf128_si256(__m256i __x, int __i) {
    __stogir_halves __v = {__x};
    return __v.half[__i & 1];
}
__STOGIR_INTRIN __m256i _mm256_insertf128_si256(__m256i __x, __m128i __y, int __i) {
    __stogir_halves __v = {__x};
    __v.half[__i & 1] = __y;
    return __v.whole;
}
__STOGIR_INTRIN __m128i _mm256_castsi256_si128(__m256i __x) {
    return _mm256_extractf128_si256(__x, 0);
}
__STOGIR_INTRIN __m256i _mm256_zextsi128_si256(__m128i __x) {
    return _mm256_set_m128i(_mm_setzero_si128(), __x);
}
__STOGIR_INTRIN __m256i _mm256_castsi128_si256(__m128i __x) {
    // The upper half is unspecified. Use a defined value for it.
    return _mm256_zextsi128_si256(__x);
}
__STOGIR_INTRIN __m256i _mm256_castps_si256(__m256 __x) { return (__m256i)__x; }
__STOGIR_INTRIN __m256i _mm256_castpd_si256(__m256d __x) { return (__m256i)__x; }
__STOGIR_INTRIN __m256 _mm256_castsi256_ps(__m256i __x) { return (__m256)__x; }
__STOGIR_INTRIN __m256d _mm256_castsi256_pd(__m256i __x) { return (__m256d)__x; }
__STOGIR_INTRIN __m256 _mm256_castpd_ps(__m256d __x) { return (__m256)__x; }
__STOGIR_INTRIN __m256d _mm256_castps_pd(__m256 __x) { return (__m256d)__x; }

__STOGIR_INTRIN __m256i _mm256_setzero_si256(void) { return (__m256i){0}; }
__STOGIR_INTRIN __m256i _mm256_set_epi64x(long long __d, long long __c, long long __b, long long __a) {
    return (__m256i){__a, __b, __c, __d};
}
__STOGIR_INTRIN __m256i _mm256_setr_epi64x(long long __a, long long __b, long long __c, long long __d) {
    return (__m256i){__a, __b, __c, __d};
}
__STOGIR_INTRIN __m256i _mm256_set_epi32(int __h, int __g, int __f, int __e, int __d, int __c, int __b, int __a) {
    return _mm256_set_m128i(_mm_set_epi32(__h, __g, __f, __e), _mm_set_epi32(__d, __c, __b, __a));
}
__STOGIR_INTRIN __m256i _mm256_setr_epi32(int __a, int __b, int __c, int __d, int __e, int __f, int __g, int __h) {
    return _mm256_set_epi32(__h, __g, __f, __e, __d, __c, __b, __a);
}
__STOGIR_INTRIN __m256i _mm256_set_epi8(
    char __e31, char __e30, char __e29, char __e28, char __e27, char __e26, char __e25, char __e24,
    char __e23, char __e22, char __e21, char __e20, char __e19, char __e18, char __e17, char __e16,
    char __e15, char __e14, char __e13, char __e12, char __e11, char __e10, char __e9, char __e8,
    char __e7, char __e6, char __e5, char __e4, char __e3, char __e2, char __e1, char __e0) {
    return (__m256i)(__STOGIR_VEC(char, 32)){
        __e0, __e1, __e2, __e3, __e4, __e5, __e6, __e7,
        __e8, __e9, __e10, __e11, __e12, __e13, __e14, __e15,
        __e16, __e17, __e18, __e19, __e20, __e21, __e22, __e23,
        __e24, __e25, __e26, __e27, __e28, __e29, __e30, __e31};
}
__STOGIR_INTRIN __m256i _mm256_setr_epi8(
    char __e0, char __e1, char __e2, char __e3, char __e4, char __e5, char __e6, char __e7,
    char __e8, char __e9, char __e10, char __e11, char __e12, char __e13, char __e14, char __e15,
    char __e16, char __e17, char __e18, char __e19, char __e20, char __e21, char __e22, char __e23,
    char __e24, char __e25, char __e26, char __e27, char __e28, char __e29, char __e30, char __e31) {
    return (__m256i)(__STOGIR_VEC(char, 32)){
        __e0, __e1, __e2, __e3, __e4, __e5, __e6, __e7,
        __e8, __e9, __e10, __e11, __e12, __e13, __e14, __e15,
        __e16, __e17, __e18, __e19, __e20, __e21, __e22, __e23,
        __e24, __e25, __e26, __e27, __e28, __e29, __e30, __e31};
}
__STOGIR_INTRIN __m256i _mm256_set_epi16(
    short __e15, short __e14, short __e13, short __e12, short __e11, short __e10, short __e9, short __e8,
    short __e7, short __e6, short __e5, short __e4, short __e3, short __e2, short __e1, short __e0) {
    return (__m256i)(__STOGIR_VEC(short, 32)){
        __e0, __e1, __e2, __e3, __e4, __e5, __e6, __e7,
        __e8, __e9, __e10, __e11, __e12, __e13, __e14, __e15};
}
__STOGIR_INTRIN __m256i _mm256_setr_epi16(
    short __e0, short __e1, short __e2, short __e3, short __e4, short __e5, short __e6, short __e7,
    short __e8, short __e9, short __e10, short __e11, short __e12, short __e13, short __e14, short __e15) {
    return (__m256i)(__STOGIR_VEC(short, 32)){
        __e0, __e1, __e2, __e3, __e4, __e5, __e6, __e7,
        __e8, __e9, __e10, __e11, __e12, __e13, __e14, __e15};
}
#define __STOGIR_BROADCAST_INT(name, T) \
    __STOGIR_INTRIN __m256i _mm256_set1_##name(T __x) { \
        __m128i __v = _mm_set1_##name(__x); \
        return _mm256_set_m128i(__v, __v); \
    }
__STOGIR_BROADCAST_INT(epi8, char)
__STOGIR_BROADCAST_INT(epi16, short)
__STOGIR_BROADCAST_INT(epi32, int)
__STOGIR_BROADCAST_INT(epi64x, long long)
#undef __STOGIR_BROADCAST_INT

__STOGIR_INTRIN __m256i _mm256_load_si256(const __m256i *__p) { return *__p; }
__STOGIR_INTRIN __m256i _mm256_loadu_si256(const __m256i_u *__p) { return *__p; }
__STOGIR_INTRIN void _mm256_store_si256(__m256i *__p, __m256i __a) { *__p = __a; }
__STOGIR_INTRIN void _mm256_storeu_si256(__m256i_u *__p, __m256i __a) { *__p = __a; }

__STOGIR_INTRIN __m256 _mm256_set_ps(float __h, float __g, float __f, float __e,
                                    float __d, float __c, float __b, float __a) {
    return (__m256){__a, __b, __c, __d, __e, __f, __g, __h};
}
__STOGIR_INTRIN __m256 _mm256_setr_ps(float __a, float __b, float __c, float __d,
                                     float __e, float __f, float __g, float __h) {
    return (__m256){__a, __b, __c, __d, __e, __f, __g, __h};
}
__STOGIR_INTRIN __m256d _mm256_set_pd(double __d, double __c, double __b, double __a) {
    return (__m256d){__a, __b, __c, __d};
}
__STOGIR_INTRIN __m256d _mm256_setr_pd(double __a, double __b, double __c, double __d) {
    return (__m256d){__a, __b, __c, __d};
}
__STOGIR_INTRIN __m256 _mm256_set1_ps(float __x) { return (__m256){__x,__x,__x,__x,__x,__x,__x,__x}; }
__STOGIR_INTRIN __m256d _mm256_set1_pd(double __x) { return (__m256d){__x,__x,__x,__x}; }
#define __STOGIR_AVX_REAL(name, T, V, H) \
    __STOGIR_INTRIN V _mm256_setzero_##name(void) { return (V){0}; } \
    __STOGIR_INTRIN V _mm256_load_##name(const T *__p) { return *(const V *)__p; } \
    __STOGIR_INTRIN V _mm256_loadu_##name(const T *__p) { return *(const V##_u *)__p; } \
    __STOGIR_INTRIN void _mm256_store_##name(T *__p, V __x) { *(V *)__p = __x; } \
    __STOGIR_INTRIN void _mm256_storeu_##name(T *__p, V __x) { *(V##_u *)__p = __x; } \
    __STOGIR_INTRIN V _mm256_add_##name(V __a, V __b) { return __a + __b; } \
    __STOGIR_INTRIN V _mm256_sub_##name(V __a, V __b) { return __a - __b; } \
    __STOGIR_INTRIN V _mm256_mul_##name(V __a, V __b) { return __a * __b; } \
    __STOGIR_INTRIN V _mm256_div_##name(V __a, V __b) { return __a / __b; } \
    __STOGIR_INTRIN V _mm256_or_##name(V __a, V __b) { return (V)((__m256i)__a | (__m256i)__b); } \
    __STOGIR_INTRIN V _mm256_and_##name(V __a, V __b) { return (V)((__m256i)__a & (__m256i)__b); } \
    __STOGIR_INTRIN V _mm256_xor_##name(V __a, V __b) { return (V)((__m256i)__a ^ (__m256i)__b); } \
    __STOGIR_INTRIN H _mm256_extractf128_##name(V __x, int __i) { return (H)_mm256_extractf128_si256((__m256i)__x, __i); } \
    __STOGIR_INTRIN V _mm256_insertf128_##name(V __x, H __y, int __i) { \
        return (V)_mm256_insertf128_si256((__m256i)__x, (__m128i)__y, __i); \
    } \
    __STOGIR_INTRIN H _mm256_cast##name##256_##name##128(V __x) { return (H)_mm256_castsi256_si128((__m256i)__x); } \
    __STOGIR_INTRIN V _mm256_cast##name##128_##name##256(H __x) { return (V)_mm256_castsi128_si256((__m128i)__x); } \
    __STOGIR_INTRIN V _mm256_zext##name##128_##name##256(H __x) { return (V)_mm256_zextsi128_si256((__m128i)__x); }
__STOGIR_AVX_REAL(ps, float, __m256, __m128)
__STOGIR_AVX_REAL(pd, double, __m256d, __m128d)
#undef __STOGIR_AVX_REAL
#endif
