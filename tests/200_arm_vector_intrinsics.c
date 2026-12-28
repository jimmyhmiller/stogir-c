// Compare each lane with scalar arithmetic. Exercise both halves of
// every widening operation, including a result wider than a machine word.
#include <stdio.h>
#include <stdint.h>
#if defined(__aarch64__) && defined(__ARM_NEON)
#include <arm_neon.h>
#include <arm_acle.h>

#define CHECK(x) do { if (!(x)) return __LINE__; } while (0)

#define WIDEN(B, W, n, narrow, wide) do { \
    narrow a = vld1q_u##B((const uint##B##_t *)p); \
    narrow b = vld1q_u##B((const uint##B##_t *)q); \
    wide r = vpaddlq_u##B(a); \
    wide t = vpadalq_u##B(r, b); \
    wide lo = vaddw_u##B(t, vget_low_u##B(a)); \
    wide hi = vaddw_high_u##B(t, a); \
    wide x = vmlal_u##B(r, vget_high_u##B(a), vget_low_u##B(b)); \
    wide y = vmlal_high_u##B(t, a, b); \
    for (int j = 0; j < n; ++j) { \
        uint##W##_t u = a[j*2] + (uint##W##_t)a[j*2+1]; \
        uint##W##_t v = u + b[j*2] + (uint##W##_t)b[j*2+1]; \
        CHECK(r[j] == u && t[j] == v); \
        CHECK(lo[j] == (uint##W##_t)(v + a[j]) && hi[j] == (uint##W##_t)(v + a[j+n])); \
        CHECK(x[j] == (uint##W##_t)(u + (uint##W##_t)a[j+n] * b[j])); \
        CHECK(y[j] == (uint##W##_t)(v + (uint##W##_t)a[j+n] * b[j+n])); \
    } \
} while (0)

#ifdef __ARM_FEATURE_CRC32
static uint32_t checksum(uint32_t initial, uint64_t bits, unsigned count, uint32_t polynomial) {
    for (unsigned j = 0; j < count; ++j) {
        uint32_t mask = 0u - ((initial ^ (uint32_t)bits) & 1u);
        initial = (initial >> 1) ^ (mask & polynomial);
        bits >>= 1;
    }
    return initial;
}
#endif

__attribute__((noinline)) static int check(uint8_t *p, uint8_t *q) {
    WIDEN(8, 16, 8, uint8x16_t, uint16x8_t);
    WIDEN(16, 32, 4, uint16x8_t, uint32x4_t);
    WIDEN(32, 64, 2, uint32x4_t, uint64x2_t);

    uint8x16_t a = vld1q_u8(p), b = vld1q_u8(q);
    uint8x16_t c = vextq_u8(a, b, 5), select = vbslq_u8(a, b, c);
    uint8x16_t shifted = vshrq_n_u8(vshlq_n_u8(a, 3), 2);
    int8x16_t signs = vshrq_n_s8(vreinterpretq_s8_u8(b), 7);
    for (int i = 0; i < 16; ++i) {
        CHECK(c[i] == (i < 11 ? a[i+5] : b[i-11]));
        CHECK(select[i] == ((a[i] & b[i]) | (~a[i] & c[i])));
        CHECK(shifted[i] == ((uint8_t)(p[i] << 3) >> 2));
        CHECK(signs[i] == (q[i] >= 128 ? -1 : 0));
    }

    int16x8_t positive = vqaddq_s16(vdupq_n_s16(32760), vdupq_n_s16(60));
    int16x8_t negative = vqaddq_s16(vdupq_n_s16(-32760), vdupq_n_s16(-60));
    for (int i = 0; i < 8; ++i) CHECK(positive[i] == 32767 && negative[i] == -32768);
    uint32x4_t v = vreinterpretq_u32_u8(a);
    v = vsetq_lane_u32(15, v, 1);
    uint32x4_t sat = vqshlq_n_u32(v, 6);
    uint32x4_t r = vminq_u32(vaddq_u32(v, vdupq_n_u32(10)), vdupq_n_u32(9999999));
    uint32_t sum = 0, least = ~0u;
    for (int i = 0; i < 4; ++i) {
        uint32_t expected = v[i] + 10;
        if (expected > 9999999) expected = 9999999;
        CHECK(r[i] == expected);
        CHECK(sat[i] == (v[i] < (1u << 26) ? v[i] << 6 : ~0u));
        sum += expected;
        if (expected < least) least = expected;
    }
    CHECK(vgetq_lane_u32(v, 1) == 15 && vaddvq_u32(r) == sum && vminvq_u32(r) == least);
#ifdef __ARM_FEATURE_DOTPROD
    uint32x4_t ud = vdotq_u32(v, a, b);
    int32x4_t sd = vdotq_s32(vdupq_n_s32(-77), (int8x16_t)a, (int8x16_t)b);
    for (int i = 0; i < 4; ++i) {
        uint32_t u = v[i];
        int32_t s = -77;
        for (int j = 4*i; j < 4*i+4; ++j) {
            u += p[j] * q[j];
            s += (int8_t)p[j] * (int8_t)q[j];
        }
        CHECK(ud[i] == u && sd[i] == s);
    }
#endif
#ifdef __ARM_FEATURE_SHA3
    uint8x16_t z = veor3q_u8(a, b, c);
    for (int i = 0; i < 16; ++i) CHECK(z[i] == (a[i] ^ b[i] ^ c[i]));
#endif
#ifdef __ARM_FEATURE_CRC32
    uint32_t seed = v[0];
    uint64_t data = vreinterpretq_u64_u8(b)[1];
#define CRC(name, bits, poly) CHECK(name(seed, data) == checksum(seed, data, bits, poly))
    CRC(__crc32b, 8, 0xedb88320);
    CRC(__crc32h, 16, 0xedb88320);
    CRC(__crc32w, 32, 0xedb88320);
    CRC(__crc32d, 64, 0xedb88320);
    CRC(__crc32cb, 8, 0x82f63b78);
    CRC(__crc32ch, 16, 0x82f63b78);
    CRC(__crc32cw, 32, 0x82f63b78);
    CRC(__crc32cd, 64, 0x82f63b78);
#endif
#if defined(__APPLE__) || defined(__ARM_FEATURE_AES)
    poly64x2_t f = vreinterpretq_p64_u8(a), g = vreinterpretq_p64_u8(b);
    poly128_t low = vmull_p64(f[0], g[0]), high = vmull_high_p64(f, g);
    for (int i = 0; i < 2; ++i) {
        poly128_t product = 0;
        for (int j = 0; j < 64; ++j)
            if ((g[i] >> j) & 1) product ^= (poly128_t)f[i] << j;
        CHECK((i ? high : low) == product);
    }
#endif
    return 0;
}
#endif

int main(void) {
#if defined(__aarch64__) && defined(__ARM_NEON)
    uint8_t a[16] __attribute__((aligned(16))), b[16] __attribute__((aligned(16)));
    for (unsigned k = 0; k < 257; ++k) {
        for (int j = 0; j < 16; ++j) {
            a[j] = k * 213 + j * 17;
            b[j] = (k + j) * 181 + 23;
        }
        int line = check(a, b);
        if (line) { printf("mismatch at line %d for input %u\n", line, k); return 1; }
    }
#endif
    puts("ok");
    return 0;
}
