#include <stdio.h>
#if defined(__linux__) && defined(__SSE2__)
#include <immintrin.h>

_Static_assert(sizeof(__m128i) == 16 && _Alignof(__m128i) == 16, "integer vector");
_Static_assert(sizeof(__m128d) == 16 && _Alignof(__m128d) == 16, "double vector");
_Static_assert(_Alignof(__m128_u) == 1 && _Alignof(__m128i_u) == 1, "unaligned loads");

static __attribute__((noinline)) void dump(__m128i x) {
    unsigned v[4];
    _mm_storeu_si128((__m128i_u *)v, x);
    printf("%08x %08x %08x %08x\n", v[0], v[1], v[2], v[3]);
}

static unsigned char buf[35];
static int evaluations;
static __attribute__((noinline)) __m128i operand(void) {
    ++evaluations;
    return _mm_loadu_si128((const __m128i_u *)(buf + 1));
}

static __attribute__((noinline)) __m128i integers(__m128i a, __m128i b) {
    __m128i c = _mm_mullo_epi16(_mm_sub_epi16(a, b), _mm_set1_epi16(-19));
    __m128i d = _mm_add_epi32(a, _mm_set_epi32(1, -2, 3, -4));
    dump(_mm_cmpeq_epi8(a, b));
    dump(_mm_cmpgt_epi16(c, b));
    dump(_mm_andnot_si128(_mm_cmpgt_epi32(a, b), c));
    dump(_mm_subs_epu8(c, b));
    dump(_mm_unpackhi_epi32(d, c));
    dump(_mm_packs_epi16(c, b));
    dump(_mm_sad_epu8(a, b));
    dump(_mm_slli_epi32(d, 3));
    dump(_mm_srai_epi16(c, 19));
    dump(_mm_srli_epi64(d, 43));
    dump(_mm_slli_si128(c, 3));
    dump(_mm_srli_si128(d, 5));
    dump(_mm_insert_epi16(d, 0xdd11, 3));
    printf("%x %x\n", _mm_movemask_epi8(c), _mm_extract_epi16(d, 5));
    return _mm_xor_si128(c, d);
}

static __attribute__((noinline)) void floats(float x) {
    __m128 a = _mm_setr_ps(x, 4, 9, 16);
    __m128 b = _mm_sqrt_ps(a);
    __m128 c = _mm_add_ps(_mm_mul_ps(a, b), _mm_set1_ps(0.75f));
    dump(_mm_castps_si128(_mm_shuffle_ps(a, b, _MM_SHUFFLE(0, 1, 2, 3))));
    dump(_mm_cvttps_epi32(c));
    dump(_mm_cvtps_epi32(c));
    __m128 low = _mm_setr_ps(-x - 0.75f, 3, 4, 5);
    printf("%d %d %d %d\n", _mm_cvt_ss2si(low), _mm_cvtt_ss2si(low),
           _mm_cvtss_si32(low), _mm_cvttss_si32(low));
    dump(_mm_castps_si128(_mm_add_ss(b, c)));
    dump(_mm_castps_si128(_mm_cmple_ps(b, _mm_set1_ps(2))));
    __m128d d = _mm_cvtps_pd(a);
    dump(_mm_castpd_si128(_mm_div_pd(d, _mm_set1_pd(2))));
    dump(_mm_castpd_si128(_mm_sqrt_sd(d, _mm_shuffle_pd(d, d, 1))));
    printf("%x %x\n", _mm_movemask_ps(_mm_cmpgt_ps(c, a)), _mm_movemask_pd(_mm_cmpeq_pd(d, d)));
}

#ifdef __SSE4_2__
static __attribute__((noinline)) void extra(__m128i a, __m128i b) {
    __m128i v = _mm_mullo_epi32(a, _mm_abs_epi32(a));
    dump(_mm_mullo_epi32(v, v));
    dump(_mm_shuffle_epi8(a, b));
    dump(_mm_alignr_epi8(a, b, 6));
    dump(_mm_blendv_epi8(a, b, a));
    dump(_mm_blend_epi16(a, b, 0xa5));
    dump(_mm_cvtepi8_epi32(a));
    dump(_mm_cvtepu16_epi32(b));
    dump(_mm_insert_epi32(a, _mm_extract_epi32(b, 3), 2));
    dump(_mm_castps_si128(_mm_floor_ps(_mm_set_ps(1.7f, -0.3f, 2.9f, 0.5f))));
    unsigned r = _mm_crc32_u32(0x7218ab, 0x201132);
    r = _mm_crc32_u16(r, 0x23ab);
    printf("%x %d %d %d\n", _mm_crc32_u8(r, 0x81), _mm_testz_si128(a, b),
           _mm_testc_si128(a, b), _mm_testnzc_si128(a, b));
}
#endif

int main(void) {
    for (int i = 0; i < 35; ++i) buf[i] = i * 17 + 91;
    __m128i a = _mm_shuffle_epi32(operand(), _MM_SHUFFLE(2, 0, 3, 1));
    __m128i b = _mm_setr_epi8(-1, 2, -3, 4, -5, 6, -7, 8, -9, 10, -11, 12, -13, 14, -15, 16);
    if (evaluations != 1) return 1;
    dump(a);
    dump(b);
    __m128i z = integers(a, b);
    _mm_storeu_si128((__m128i_u *)(buf + 17), z);
    dump(_mm_loadu_si128((const __m128i_u *)(buf + 17)));
    dump(_mm_loadl_epi64((const __m128i_u *)(buf + 18)));
    if (buf[16] != (unsigned char)(16 * 17 + 91) || buf[33] != (unsigned char)(33 * 17 + 91)) return 2;
    floats(1.0f);
#ifdef __SSE4_2__
    extra(a, b);
#endif
    return 0;
}
#else
int main(void) { return 0; }
#endif
