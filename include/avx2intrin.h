#ifndef _STOGIR_AVX2INTRIN_H
#define _STOGIR_AVX2INTRIN_H
#include <avxintrin.h>

typedef __STOGIR_VEC(unsigned char, 32) __stogir_u8x32;
typedef __STOGIR_VEC(unsigned short, 32) __stogir_u16x16;
typedef __STOGIR_VEC(unsigned int, 32) __stogir_u32x8;
typedef __STOGIR_VEC(unsigned long long, 32) __stogir_u64x4;

__STOGIR_INTRIN __m128i _mm256_extracti128_si256(__m256i __x, int __i) {
    return _mm256_extractf128_si256(__x, __i);
}
__STOGIR_INTRIN __m256i _mm256_inserti128_si256(__m256i __x, __m128i __y, int __i) {
    return _mm256_insertf128_si256(__x, __y, __i);
}
__STOGIR_INTRIN __m256i _mm256_broadcastsi128_si256(__m128i __x) {
    return _mm256_set_m128i(__x, __x);
}
__STOGIR_INTRIN int _mm256_movemask_epi8(__m256i __x) {
    __stogir_halves __v = {__x};
    return (int)(_mm_movemask_epi8(__v.half[0]) | ((unsigned)_mm_movemask_epi8(__v.half[1]) << 16));
}

// Wrapping arithmetic is unsigned at the lane width.
#define __STOGIR_AVX_INT(name, T, op) \
    __STOGIR_INTRIN __m256i _mm256_##name(__m256i __a, __m256i __b) { \
        return (__m256i)((T)__a op (T)__b); \
    }
__STOGIR_AVX_INT(and_si256, __m256i, &)
__STOGIR_AVX_INT(or_si256, __m256i, |)
__STOGIR_AVX_INT(xor_si256, __m256i, ^)
__STOGIR_AVX_INT(add_epi8, __stogir_u8x32, +)
__STOGIR_AVX_INT(add_epi16, __stogir_u16x16, +)
__STOGIR_AVX_INT(add_epi32, __stogir_u32x8, +)
__STOGIR_AVX_INT(add_epi64, __stogir_u64x4, +)
__STOGIR_AVX_INT(sub_epi8, __stogir_u8x32, -)
__STOGIR_AVX_INT(sub_epi16, __stogir_u16x16, -)
__STOGIR_AVX_INT(sub_epi32, __stogir_u32x8, -)
__STOGIR_AVX_INT(sub_epi64, __stogir_u64x4, -)
__STOGIR_AVX_INT(mullo_epi16, __stogir_u16x16, *)
__STOGIR_AVX_INT(mullo_epi32, __stogir_u32x8, *)
#undef __STOGIR_AVX_INT

// Unpack, pack, shuffle and horizontal operations all restart at the
// 128-bit boundary. Keep that boundary explicit in their definitions.
#define __STOGIR_AVX_HALVES(name, op) \
    __STOGIR_INTRIN __m256i _mm256_##name(__m256i __x, __m256i __y) { \
        __stogir_halves __a = {__x}, __b = {__y}; \
        return _mm256_set_m128i(_mm_##op(__a.half[1], __b.half[1]), _mm_##op(__a.half[0], __b.half[0])); \
    }
__STOGIR_AVX_HALVES(andnot_si256, andnot_si128)
#define __STOGIR_AVX_BIN(name) __STOGIR_AVX_HALVES(name, name)
__STOGIR_AVX_BIN(adds_epi8)
__STOGIR_AVX_BIN(adds_epi16)
__STOGIR_AVX_BIN(adds_epu8)
__STOGIR_AVX_BIN(adds_epu16)
__STOGIR_AVX_BIN(subs_epi8)
__STOGIR_AVX_BIN(subs_epi16)
__STOGIR_AVX_BIN(subs_epu8)
__STOGIR_AVX_BIN(subs_epu16)
__STOGIR_AVX_BIN(avg_epu8)
__STOGIR_AVX_BIN(avg_epu16)
__STOGIR_AVX_BIN(max_epi8)
__STOGIR_AVX_BIN(max_epu8)
__STOGIR_AVX_BIN(max_epi16)
__STOGIR_AVX_BIN(max_epu16)
__STOGIR_AVX_BIN(max_epi32)
__STOGIR_AVX_BIN(max_epu32)
__STOGIR_AVX_BIN(min_epi8)
__STOGIR_AVX_BIN(min_epu8)
__STOGIR_AVX_BIN(min_epi16)
__STOGIR_AVX_BIN(min_epu16)
__STOGIR_AVX_BIN(min_epi32)
__STOGIR_AVX_BIN(min_epu32)
__STOGIR_AVX_BIN(cmpeq_epi8)
__STOGIR_AVX_BIN(cmpeq_epi16)
__STOGIR_AVX_BIN(cmpeq_epi32)
__STOGIR_AVX_BIN(cmpeq_epi64)
__STOGIR_AVX_BIN(cmpgt_epi8)
__STOGIR_AVX_BIN(cmpgt_epi16)
__STOGIR_AVX_BIN(cmpgt_epi32)
__STOGIR_AVX_BIN(cmpgt_epi64)
__STOGIR_AVX_BIN(hadd_epi16)
__STOGIR_AVX_BIN(hadd_epi32)
__STOGIR_AVX_BIN(hadds_epi16)
__STOGIR_AVX_BIN(hsub_epi16)
__STOGIR_AVX_BIN(hsub_epi32)
__STOGIR_AVX_BIN(hsubs_epi16)
__STOGIR_AVX_BIN(madd_epi16)
__STOGIR_AVX_BIN(maddubs_epi16)
__STOGIR_AVX_BIN(mul_epi32)
__STOGIR_AVX_BIN(mul_epu32)
__STOGIR_AVX_BIN(mulhi_epi16)
__STOGIR_AVX_BIN(mulhi_epu16)
__STOGIR_AVX_BIN(mulhrs_epi16)
__STOGIR_AVX_BIN(packs_epi16)
__STOGIR_AVX_BIN(packs_epi32)
__STOGIR_AVX_BIN(packus_epi16)
__STOGIR_AVX_BIN(packus_epi32)
__STOGIR_AVX_BIN(sad_epu8)
__STOGIR_AVX_BIN(shuffle_epi8)
__STOGIR_AVX_BIN(sign_epi8)
__STOGIR_AVX_BIN(sign_epi16)
__STOGIR_AVX_BIN(sign_epi32)
__STOGIR_AVX_BIN(unpacklo_epi8)
__STOGIR_AVX_BIN(unpackhi_epi8)
__STOGIR_AVX_BIN(unpacklo_epi16)
__STOGIR_AVX_BIN(unpackhi_epi16)
__STOGIR_AVX_BIN(unpacklo_epi32)
__STOGIR_AVX_BIN(unpackhi_epi32)
__STOGIR_AVX_BIN(unpacklo_epi64)
__STOGIR_AVX_BIN(unpackhi_epi64)
#undef __STOGIR_AVX_BIN
#undef __STOGIR_AVX_HALVES

__STOGIR_INTRIN __m256i _mm256_blendv_epi8(__m256i __a, __m256i __b, __m256i __mask) {
    __stogir_halves __x = {__a}, __y = {__b}, __m = {__mask};
    return _mm256_set_m128i(_mm_blendv_epi8(__x.half[1], __y.half[1], __m.half[1]),
                            _mm_blendv_epi8(__x.half[0], __y.half[0], __m.half[0]));
}
#define __STOGIR_AVX_SHIFT(op, size) \
    __STOGIR_INTRIN __m256i _mm256_##op##_epi##size(__m256i __a, __m128i __n) { \
        __stogir_halves __x = {__a}; \
        return _mm256_set_m128i(_mm_##op##_epi##size(__x.half[1], __n), _mm_##op##_epi##size(__x.half[0], __n)); \
    } \
    __STOGIR_INTRIN __m256i _mm256_##op##i_epi##size(__m256i __a, int __n) { \
        return _mm256_##op##_epi##size(__a, _mm_cvtsi32_si128((unsigned char)__n)); \
    }
__STOGIR_AVX_SHIFT(sll, 16)
__STOGIR_AVX_SHIFT(sll, 32)
__STOGIR_AVX_SHIFT(sll, 64)
__STOGIR_AVX_SHIFT(srl, 16)
__STOGIR_AVX_SHIFT(srl, 32)
__STOGIR_AVX_SHIFT(srl, 64)
__STOGIR_AVX_SHIFT(sra, 16)
__STOGIR_AVX_SHIFT(sra, 32)
#undef __STOGIR_AVX_SHIFT

// Each pair of immediate bits selects a 64-bit element across the
// full vector. Evaluate the source once even for a broadcast.
#define __STOGIR_PERMUTE4(type, a, n) \
    __extension__ ({ type __v = (a); \
        __builtin_shufflevector(__v, __v, (n) & 3, ((n) >> 2) & 3, \
                               ((n) >> 4) & 3, ((n) >> 6) & 3); })
#define _mm256_permute4x64_epi64(a, n) __STOGIR_PERMUTE4(__m256i, a, n)
#define _mm256_permute4x64_pd(a, n) __STOGIR_PERMUTE4(__m256d, a, n)

#define __STOGIR_AVX_IMM(op, a, n) \
    __extension__ ({ __stogir_halves __parts = {(a)}; \
        _mm256_set_m128i(op(__parts.half[1], n), op(__parts.half[0], n)); })
#define _mm256_shuffle_epi32(a, n) __STOGIR_AVX_IMM(_mm_shuffle_epi32, a, n)
#define _mm256_shufflehi_epi16(a, n) __STOGIR_AVX_IMM(_mm_shufflehi_epi16, a, n)
#define _mm256_shufflelo_epi16(a, n) __STOGIR_AVX_IMM(_mm_shufflelo_epi16, a, n)
#define _mm256_slli_si256(a, n) __STOGIR_AVX_IMM(_mm_slli_si128, a, n)
#define _mm256_srli_si256(a, n) __STOGIR_AVX_IMM(_mm_srli_si128, a, n)
#define _mm256_bslli_epi128(a, n) _mm256_slli_si256(a, n)
#define _mm256_bsrli_epi128(a, n) _mm256_srli_si256(a, n)
#endif
