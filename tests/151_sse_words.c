// SSE2 quadword products ignore odd input lanes. The scalar shift
// counts do not wrap at 64 or truncate to eight bits.
#include <stdio.h>
#if defined(__SSE2__) && defined(__x86_64__)
#include <emmintrin.h>
#include <stdint.h>
#include <string.h>

static __attribute__((noinline)) int check(__m128i a, __m128i b, int n)
{
    uint32_t words[4], factors[4], shuffled[4];
    uint64_t product[2], left[2], right[2];
    memcpy(words, &a, 16);
    memcpy(factors, &b, 16);
    __m128i p = _mm_mul_epu32(a, b);
    __m128i l = _mm_slli_epi64(p, n);
    __m128i r = _mm_srli_epi64(p, n);
    memcpy(product, &p, 16);
    memcpy(left, &l, 16);
    memcpy(right, &r, 16);
    for (int i = 0; i < 2; ++i) {
        uint64_t want = (uint64_t)words[2*i] * factors[2*i];
        if (product[i] != want) return 1;
        if (left[i] != ((unsigned)n < 64 ? want << n : 0)) return 2;
        if (right[i] != ((unsigned)n < 64 ? want >> n : 0)) return 3;
    }
    __m128i q = _mm_shuffle_epi32(a, _MM_SHUFFLE(0, 3, 0, 1));
    memcpy(shuffled, &q, 16);
    if (shuffled[0] != words[1] || shuffled[1] != words[0] ||
        shuffled[2] != words[3] || shuffled[3] != words[0]) return 4;
    __m128i halves = _mm_shuffle_epi32(_mm_shuffle_epi32(a, 0x4e), 0x4e);
    if (memcmp(&a, &halves, 16)) return 5;
    q = _mm_add_epi64(_mm_srli_epi64(p, 47), _mm_slli_epi64(p, 32));
    memcpy(left, &q, 16);
    for (int i = 0; i < 2; ++i)
        if (left[i] != (product[i] >> 47) + (product[i] << 32)) return 6;
    if (n == 256) {
        q = _mm_or_si128(_mm_srli_epi32(a, n), _mm_slli_epi16(b, n));
        q = _mm_or_si128(q, _mm_slli_epi64(a, 64));
        __m128i zero = _mm_setzero_si128();
        if (memcmp(&q, &zero, 16)) return 7;
    }
    return 0;
}
#endif

int main(void)
{
#if defined(__SSE2__) && defined(__x86_64__)
    static const int amounts[] = { 0, 1, 15, 31, 32, 47, 63, 64, 65, 255, 256, 257, -1, -256 };
    __m128i v[2] = { _mm_set_epi32(0, -1, 12, 0x76543210), _mm_set_epi32(-1, -3, 8, -5) };
    int i = 0;
    __m128i a = _mm_shuffle_epi32(v[i++], 0xe4);
    if (i != 1 || memcmp(&a, &v[0], 16)) return 8;
    for (unsigned k = 0; k < sizeof amounts / sizeof amounts[0]; ++k) {
        int result = check(a, v[1], amounts[k]);
        if (result) return result;
    }
#endif
    puts("ok");
    return 0;
}
