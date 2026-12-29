// Run with -mavx2 on x86-64. Include both halves and guard both ends
// of each unaligned destination. Use Clang as the bit-for-bit oracle.
#include <immintrin.h>
#include <stdio.h>
#include <stdint.h>

_Static_assert(sizeof(__m256i) == 32 && _Alignof(__m256i) == 32, "integer vector");
_Static_assert(sizeof(__m256) == 32 && _Alignof(__m256d) == 32, "floating vector");
_Static_assert(_Alignof(__m256i_u) == 1 && _Alignof(__m256_u) == 1, "unaligned vectors");

static _Alignas(32) unsigned char data[128];
static int calls;

static __attribute__((noinline)) __m256i operand(void) {
    ++calls;
    return _mm256_loadu_si256((const __m256i_u *)(data + 1));
}
static __attribute__((noinline)) void dump(__m256i x) {
    unsigned char bytes[34];
    bytes[0] = 42;
    bytes[33] = 23;
    _mm256_storeu_si256((__m256i_u *)(bytes + 1), x);
    for (int j = 0; j < 34; ++j) printf("%02x", bytes[j]);
    putchar('\n');
}

static void halves(__m256i a, __m256i b) {
    dump(_mm256_set_m128i(_mm256_castsi256_si128(b), _mm256_extracti128_si256(a, 1)));
    dump(_mm256_zextsi128_si256(_mm256_castsi256_si128(a)));
    dump(_mm256_inserti128_si256(a, _mm256_extracti128_si256(b, 0), 1));
    dump(_mm256_broadcastsi128_si256(_mm256_extracti128_si256(a, 1)));
    dump(_mm256_setr_epi8(0,1,2,3,4,5,8,9,-128,-128,-128,-128,-128,-128,-128,-128,
                           16,17,18,19,20,21,24,25,-128,-128,-128,-128,-128,-128,-128,-128));
    dump(_mm256_set_epi8(-1,-2,-3,-4,-5,-6,-7,-8,8,9,10,11,12,13,14,15,
                          16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31));
    dump(_mm256_setr_epi16(0,1,2,3,4,5,6,7,-8,-9,-10,-11,12,13,14,-32768));
    dump(_mm256_set_epi16(0,1,2,3,4,5,6,7,-8,-9,-10,-11,12,13,14,-32768));
    dump(_mm256_permute4x64_epi64(operand(), 0xe8));
    dump(_mm256_permute4x64_epi64(b, 0x1b));
    dump(_mm256_permute4x64_epi64(a, 255));
    dump(_mm256_castpd_si256(_mm256_permute4x64_pd(_mm256_castsi256_pd(b), 0x8d)));
    dump(_mm256_shuffle_epi32(operand(), 0x93));
    dump(_mm256_shufflehi_epi16(a, 0xcd));
    dump(_mm256_shufflelo_epi16(b, 0x11));
    dump(_mm256_slli_si256(a, 9));
    dump(_mm256_srli_si256(b, 14));
    dump(_mm256_blendv_epi8(a, b, _mm256_set1_epi32(0x80008000u)));
    dump(_mm256_slli_epi32(a, 13));
    dump(_mm256_srai_epi16(b, 22));
    dump(_mm256_srli_epi64(a, 64));
    dump(_mm256_sll_epi16(a, _mm_cvtsi32_si128(data[3] & 31)));
    printf("%08x %d\n", (unsigned)_mm256_movemask_epi8(a), calls);
}

static void arithmetic(__m256i a, __m256i b) {
    dump(_mm256_add_epi16(_mm256_add_epi8(a,b), _mm256_set1_epi16(-215)));
    dump(_mm256_sub_epi32(_mm256_mullo_epi32(a,b), _mm256_setr_epi32(1,2,3,4,5,6,7,8)));
    dump(_mm256_mullo_epi16(_mm256_add_epi64(a,b), _mm256_set_epi64x(1,-1,3,-3)));
    dump(_mm256_andnot_si256(_mm256_or_si256(a,b), _mm256_set1_epi8(11)));
    dump(_mm256_adds_epi8(a, b));
    dump(_mm256_adds_epi16(a, b));
    dump(_mm256_adds_epu8(a, b));
    dump(_mm256_adds_epu16(a, b));
    dump(_mm256_subs_epi8(a, b));
    dump(_mm256_subs_epi16(a, b));
    dump(_mm256_subs_epu8(a, b));
    dump(_mm256_subs_epu16(a, b));
    dump(_mm256_avg_epu8(a, b));
    dump(_mm256_avg_epu16(a, b));
    dump(_mm256_max_epi8(a, b));
    dump(_mm256_max_epu8(a, b));
    dump(_mm256_max_epi16(a, b));
    dump(_mm256_max_epu16(a, b));
    dump(_mm256_max_epi32(a, b));
    dump(_mm256_max_epu32(a, b));
    dump(_mm256_min_epi8(a, b));
    dump(_mm256_min_epu8(a, b));
    dump(_mm256_min_epi16(a, b));
    dump(_mm256_min_epu16(a, b));
    dump(_mm256_min_epi32(a, b));
    dump(_mm256_min_epu32(a, b));
    dump(_mm256_cmpeq_epi8(a, b));
    dump(_mm256_cmpeq_epi16(a, b));
    dump(_mm256_cmpeq_epi32(a, b));
    dump(_mm256_cmpeq_epi64(a, b));
    dump(_mm256_cmpgt_epi8(a, b));
    dump(_mm256_cmpgt_epi16(a, b));
    dump(_mm256_cmpgt_epi32(a, b));
    dump(_mm256_cmpgt_epi64(a, b));
    dump(_mm256_hadd_epi16(a, b));
    dump(_mm256_hadd_epi32(a, b));
    dump(_mm256_hadds_epi16(a, b));
    dump(_mm256_hsub_epi16(a, b));
    dump(_mm256_hsub_epi32(a, b));
    dump(_mm256_hsubs_epi16(a, b));
    dump(_mm256_madd_epi16(a, b));
    dump(_mm256_maddubs_epi16(a, b));
    dump(_mm256_mul_epi32(a, b));
    dump(_mm256_mul_epu32(a, b));
    dump(_mm256_mulhi_epi16(a, b));
    dump(_mm256_mulhi_epu16(a, b));
    dump(_mm256_mulhrs_epi16(a, b));
    dump(_mm256_packs_epi16(a, b));
    dump(_mm256_packs_epi32(a, b));
    dump(_mm256_packus_epi16(a, b));
    dump(_mm256_packus_epi32(a, b));
    dump(_mm256_sad_epu8(a, b));
    dump(_mm256_shuffle_epi8(a, b));
    dump(_mm256_sign_epi8(a, b));
    dump(_mm256_sign_epi16(a, b));
    dump(_mm256_sign_epi32(a, b));
    dump(_mm256_unpacklo_epi8(a, b));
    dump(_mm256_unpackhi_epi8(a, b));
    dump(_mm256_unpacklo_epi16(a, b));
    dump(_mm256_unpackhi_epi16(a, b));
    dump(_mm256_unpacklo_epi32(a, b));
    dump(_mm256_unpackhi_epi32(a, b));
    dump(_mm256_unpacklo_epi64(a, b));
    dump(_mm256_unpackhi_epi64(a, b));
}

#ifdef TEST_PCLMUL
static __attribute__((target("pclmul"))) void carryless(__m256i x, __m256i y) {
    __m128i a = _mm256_castsi256_si128(x), b = _mm256_extracti128_si256(y, 1);
    dump(_mm256_set_m128i(_mm_clmulepi64_si128(a,b,0), _mm_clmulepi64_si128(a,b,1)));
    dump(_mm256_set_m128i(_mm_clmulepi64_si128(a,b,16), _mm_clmulepi64_si128(a,b,17)));
}
#endif

#ifdef TEST_BMI2
static __attribute__((target("bmi2"))) int check_bzhi(void) {
    for (unsigned n = 0; n <= 520; ++n) {
        unsigned x = 0xfefefeedU;
        unsigned long long y = 0x9876543210abcdefULL;
        unsigned k = (unsigned char)n;
        unsigned want = k >= 32 ? x : x & ((1u << k) - 1);
        unsigned long long high = k >= 64 ? y : y & ((1ULL << k) - 1);
        if (_bzhi_u32(x, n) != want || _bzhi_u64(y, n) != high) return 1;
    }
    return 0;
}
#endif

int main(void) {
#ifdef TEST_BMI2
    if (check_bzhi()) return 1;
#endif
    unsigned r = 7;
    for (int i = 0; i < 9; ++i) {
        for (int j = 0; j < 128; ++j) {
            r = 1664525u * r + 1013904223u;
            data[j] = i == 0 ? (j & 1 ? 128 : 255) : r >> 24;
        }
        __m256i a = _mm256_load_si256((const __m256i *)data);
        __m256i b = _mm256_loadu_si256((const __m256i_u *)(data + 33 + i));
        halves(a, b);
        arithmetic(a, b);
#ifdef TEST_PCLMUL
        carryless(a, b);
#endif
    }
    __m256 f = _mm256_setr_ps(1,2,3,4,5,6,7,8);
    dump(_mm256_castps_si256(_mm256_sub_ps(_mm256_mul_ps(f,f), _mm256_set1_ps(0.25f))));
    __m256d d = _mm256_set_pd(1,2,3,4);
    dump(_mm256_castpd_si256(_mm256_div_pd(_mm256_add_pd(d,d), _mm256_set1_pd(8))));
    return calls != 9;
}
