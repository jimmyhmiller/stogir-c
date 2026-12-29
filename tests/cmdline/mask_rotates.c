// Test vector masks, rotates with narrow counts and promoted values.
// The driver is compiled separately to keep the oracle independent.
#ifdef DRIVER
#include <stdio.h>
unsigned turn16(unsigned, unsigned);
unsigned turn8(unsigned, unsigned);
unsigned turn32(unsigned, unsigned);
unsigned long long turn64(unsigned long long, unsigned);
unsigned long long left64(unsigned long long, unsigned);
unsigned long long right64(unsigned long long, unsigned);
unsigned long long partial64(unsigned long long, unsigned);
#ifdef __aarch64__
unsigned long long match_rows(const unsigned char *, unsigned char, unsigned);
unsigned long long match_pairs(const unsigned short *, unsigned char, unsigned);
unsigned long long match_quads(const unsigned char *, unsigned char, unsigned);
#endif
unsigned constant_turn(unsigned);
unsigned shifted(unsigned, unsigned);
unsigned wide_count(unsigned, unsigned);
unsigned unrelated(unsigned, unsigned, unsigned);
unsigned mixed(unsigned, unsigned);
unsigned select_hint(unsigned, unsigned char *, unsigned char *);
unsigned scan(unsigned, unsigned char *);
unsigned top_bit32(unsigned);
unsigned top_bit64(unsigned long long);
unsigned top_or_none(unsigned);
unsigned top_or_none64(unsigned long long);
unsigned count_and_top(unsigned);
#ifdef __x86_64__
int aligned_path(int, int);
unsigned byte_mask(const unsigned char *, unsigned char);
unsigned all_bytes(const unsigned char *);
#endif
#define CHECK(e) do { if (!(e)) { fprintf(stderr, "check failed at %d\n", __LINE__); return 1; } } while (0)
int main(void) {
    unsigned char data[19] = {0};
    data[0] = 2;
    data[18] = 3;
    CHECK(select_hint(0, &data[0], &data[18]) == 5);
    CHECK(select_hint(1, &data[0], &data[18]) == 5);
    CHECK(top_or_none(0) == 32);
    CHECK(top_or_none64(0) == 64);
    CHECK(count_and_top(0) == 0);
    for (unsigned bit = 0; bit < 64; ++bit) {
        unsigned long long x = 1ULL << bit;
        CHECK(top_bit64(x) == bit);
        CHECK(top_or_none64(x) == bit);
        CHECK(top_bit64(x | (x - 1)) == bit);
        if (bit < 32) {
            CHECK(top_bit32((unsigned)x) == bit);
            CHECK(top_or_none((unsigned)(x | (x - 1))) == bit);
            CHECK(count_and_top((unsigned)x) == (31 - bit) * 64 + bit);
        }
    }
    for (unsigned i = 0; i < 65536; ++i) {
#ifdef __aarch64__
        unsigned long long mask = 0;
        for (unsigned k = 0; k < 16; ++k) {
            data[k + 1] = (i >> k & 1) ? 213 : (unsigned char)(k * 7);
            mask |= (unsigned long long)(i >> k & 1) << (4 * k + 3);
        }
        for (unsigned k = 0; k < 16; ++k)
            CHECK(match_rows(data + 1, 213, k) == ((mask >> (4 * k)) | (mask << (-4u * k & 63))));
#endif
#ifdef __x86_64__
        for (unsigned k = 0; k < 16; ++k)
            data[k + 1] = (i >> k & 1) ? 213 : (unsigned char)(k * 7);
        CHECK(byte_mask(data + 1, 213) == i);
        CHECK(all_bytes(data + 1) == i);
        unsigned sum = 0;
        for (unsigned k = 0; k < 16; ++k) if (i >> k & 1) sum += data[k + 1];
        CHECK(scan(i, data + 1) == sum);
        CHECK(aligned_path(i, i & 1) == i + (i & 1 ? 5 : 3));
#endif
        unsigned x = (i * 0x9e37u << 16) | i;
        unsigned long long wide = ((unsigned long long)x << 32) | (x * 11939u);
#ifdef __aarch64__
        // The two deinterleaving patterns pack 2 bits and 1 bit per byte.
        unsigned short aligned[32];
        unsigned char *tags = (unsigned char *)aligned;
        unsigned long long pairs = 0;
        for (unsigned j = 0; j < 64; ++j) {
            unsigned long long match = (wide >> j) & 1;
            tags[j] = match ? 213 : 17;
            if (j < 32) pairs |= 3 * match << (2 * j);
        }
        unsigned by = i & 63;
        CHECK(match_quads(tags, 213, i) == ((wide >> by) | (wide << (-by & 63))));
        by = (2 * i) & 63;
        CHECK(match_pairs(aligned, 213, i) == ((pairs >> by) | (pairs << (-by & 63))));
#endif
        for (unsigned j = 0; j < 64; ++j) {
            unsigned count = j | (x << 6);
            CHECK(turn64(wide, count) == ((wide >> j) | (wide << (-j & 63))));
            CHECK(right64(wide, count) == ((wide >> j) | (wide << (-j & 63))));
            CHECK(left64(wide, count) == ((wide << j) | (wide >> (-j & 63))));
            CHECK(partial64(wide, count) == ((wide >> j) | (wide << (-(j & 31) & 63))));
        }
        unsigned rep16 = i * 0x10001u;
        unsigned rep8 = (x & 255u) * 0x1010101u;
        CHECK(constant_turn(x) == (((rep16 >> 5) & 65535u) ^ ((rep8 >> 2) & 255u)));
        for (unsigned j = 0; j < 32; ++j) {
            unsigned k = j | (x << 5);
            CHECK(turn16(x, k) == ((rep16 >> (j & 15)) & 65535u));
            CHECK(turn8(x, k) == ((rep8 >> (-j & 7)) & 255u));
            CHECK(turn32(x, k) == ((x >> j) | (x << (-j & 31))));
            // These also use opposite shifts, but a short rotate changes their result.
            CHECK(shifted(x, k) == (((x >> (j & 15)) | (x << (-j & 15))) & 65535u));
            CHECK(wide_count(x, k) == (((i >> j) | (i << (-j & 15))) & 65535u));
            CHECK(unrelated(x, k, k + 3) == (((i >> (j & 15)) | (i << (-(j + 3) & 15))) & 65535u));
            CHECK(mixed(x, k) == ((i >> (j & 15)) | (i << (-j & 15))));
        }
    }
    return 0;
}
#else
unsigned top_bit32(unsigned x) {
    return 31 - __builtin_clz(x);
}
unsigned top_bit64(unsigned long long x) {
    return 63 - __builtin_clzll(x);
}
unsigned top_or_none64(unsigned long long x) {
    return x ? 63 - __builtin_clzll(x) : 64;
}
unsigned top_or_none(unsigned x) {
    return x ? 31 - __builtin_clz(x) : 32;
}
unsigned count_and_top(unsigned x) {
    if (!x) return 0;
    unsigned n = __builtin_clz(x);
    return n * 64 + (31 - n);
}
unsigned turn16(unsigned x, unsigned n) {
    unsigned short s = x;
    return (unsigned short)(((unsigned long)s >> (n & 15)) | ((unsigned)s << (-(n & 15) & 15)));
}
unsigned turn8(unsigned x, unsigned n) {
    unsigned char b = x;
    return (unsigned char)((b << (n & 7)) | (b >> (-n & 7)));
}
unsigned turn32(unsigned x, unsigned n) {
    return (x >> (n & 31)) | (x << (-n & 31));
}
unsigned long long turn64(unsigned long long x, unsigned n) {
    n &= 63;
    return (x >> n) | (x << ((0u - n) & 63));
}
unsigned long long left64(unsigned long long x, unsigned n) {
    n &= 63;
    return (x >> ((64u - n) & 63)) | (x << n);
}
unsigned long long right64(unsigned long long x, unsigned n) {
    n &= 63;
    return (x << ((64u - n) & 63)) | (x >> n);
}
unsigned long long partial64(unsigned long long x, unsigned n) {
    return (x >> (n & 63)) | (x << (-(n & 31) & 63));
}
#ifdef __aarch64__
#include <arm_neon.h>
unsigned long long match_rows(const unsigned char *p, unsigned char x, unsigned n) {
    uint8x16_t matches = vceqq_u8(vld1q_u8(p), vdupq_n_u8(x));
    uint8x8_t packed = vshrn_n_u16(vreinterpretq_u16_u8(matches), 4);
    return turn64(vget_lane_u64(vreinterpret_u64_u8(packed), 0), n * 4) & 0x8888888888888888ULL;
}
unsigned long long match_pairs(const unsigned short *p, unsigned char x, unsigned n) {
    uint16x8x2_t fields = vld2q_u16(p);
    uint8x16_t v = vdupq_n_u8(x);
    uint8x16_t a = vceqq_u8(vreinterpretq_u8_u16(fields.val[0]), v);
    uint8x16_t b = vceqq_u8(vreinterpretq_u8_u16(fields.val[1]), v);
    uint8x8_t lo = vshrn_n_u16(vreinterpretq_u16_u8(a), 6);
    uint8x8_t hi = vshrn_n_u16(vreinterpretq_u16_u8(b), 6);
    uint8x8_t result = vsli_n_u8(lo, hi, 4);
    return turn64(vget_lane_u64(vreinterpret_u64_u8(result), 0), n * 2);
}
unsigned long long match_quads(const unsigned char *p, unsigned char x, unsigned n) {
    uint8x16x4_t fields = vld4q_u8(p);
    uint8x16_t v = vdupq_n_u8(x);
    uint8x16_t lo = vsriq_n_u8(vceqq_u8(fields.val[1], v), vceqq_u8(fields.val[0], v), 1);
    uint8x16_t hi = vsriq_n_u8(vceqq_u8(fields.val[3], v), vceqq_u8(fields.val[2], v), 1);
    uint8x16_t nibbles = vsriq_n_u8(hi, lo, 2);
    uint8x16_t packed = vsriq_n_u8(nibbles, nibbles, 4);
    uint8x8_t result = vshrn_n_u16(vreinterpretq_u16_u8(packed), 4);
    return turn64(vget_lane_u64(vreinterpret_u64_u8(result), 0), n);
}
#endif
unsigned constant_turn(unsigned x) {
    unsigned s = (unsigned short)x, b = (unsigned char)x;
    return (unsigned short)((s >> 5) | (s << 11)) ^ (unsigned char)((b >> 2) | (b << 6));
}
unsigned shifted(unsigned x, unsigned n) {
    return (unsigned short)((x >> (n & 15)) | (x << (-n & 15)));
}
unsigned wide_count(unsigned x, unsigned n) {
    x &= 65535;
    return (unsigned short)((x >> (n & 31)) | (x << (-n & 15)));
}
unsigned unrelated(unsigned x, unsigned n, unsigned m) {
    x &= 65535;
    return (unsigned short)((x >> (n & 15)) | (x << (-m & 15)));
}
unsigned mixed(unsigned x, unsigned n) {
    x &= 65535;
    return (x >> (n & 15)) | (x << (-n & 15));
}
unsigned select_hint(unsigned c, unsigned char *a, unsigned char *b) {
    if (c) __builtin_prefetch(a);
    else __builtin_prefetch(b);
    return *a + *b;
}
unsigned scan(unsigned mask, unsigned char *data) {
    unsigned sum = 0;
    for (; mask; mask &= mask - 1) sum += data[__builtin_ctz(mask)];
    return sum;
}
#ifdef __x86_64__
#include <emmintrin.h>
#if !__has_builtin(__builtin_ia32_pmovmskb128)
#error "SSE2 byte mask missing"
#endif
unsigned all_bytes(const unsigned char *src) {
    return _mm_movemask_epi8(_mm_loadu_si128((const __m128i_u *)src));
}
unsigned byte_mask(const unsigned char *src, unsigned char key) {
    int bits[4] = {0};
    __m128i keys = _mm_set1_epi8(key);
    for (int i = 0; i < 1; ++i) {
        __m128i bytes = _mm_loadu_si128((const __m128i_u *)(src + i * 16));
        bits[i] = _mm_movemask_epi8(_mm_cmpeq_epi8(bytes, keys));
    }
    return bits[0];
}
// A branch over an expanded inline instruction still needs relocation.
// The other functions in this file have no such requirement.
static inline __attribute__((always_inline)) int add5(int x) {
    __asm__ volatile(".p2align 5\n\t.rept 160\n\tnop\n\t.endr\n\taddl $5, %0" : "+r"(x) : : "cc");
    return x;
}
int aligned_path(int x, int take) { return take ? add5(x) : x + 3; }
#endif
#endif
