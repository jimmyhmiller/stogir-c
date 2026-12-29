// Check consecutive-register operands, lane order and partial-bit masks.
// Use every byte index, including the 224 values that must yield zero.
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#if defined(__aarch64__) && defined(__ARM_NEON)
#include <arm_neon.h>
#define CHECK(x) do { if (!(x)) return __LINE__; } while (0)

static __attribute__((noinline)) int check(const uint8_t *bytes, const uint16_t *words,
                                           const uint8_t *indices, uint64_t bits)
{
    uint8x16x4_t fields = vld4q_u8(bytes);
    uint16x8x2_t pair = vld2q_u16(words);
    for (int j = 0; j < 4; ++j)
        for (int i = 0; i < 16; ++i)
            CHECK(fields.val[j][i] == bytes[i*4+j]);
    for (int j = 0; j < 2; ++j)
        for (int i = 0; i < 8; ++i)
            CHECK(pair.val[j][i] == words[i*2+j]);

    uint8x16x2_t table = {{ fields.val[3], fields.val[1] }};
    uint8x16_t selected = vqtbl2q_u8(table, vld1q_u8(indices));
    uint8x16_t a = fields.val[0], b = fields.val[2];
    uint8x16_t right = vsriq_n_u8(a, b, 3);
    uint8x16_t full = vsriq_n_u8(b, a, 8);
    uint8x16_t self = vsriq_n_u8(a, a, 1);
    uint8x16_t dup_tag = vdupq_n_u8((uint8_t)bits);
    for (int i = 0; i < 16; ++i) {
        unsigned at = indices[i];
        CHECK(selected[i] == (at < 32 ? bytes[4*(at & 15)+(at < 16 ? 3 : 1)] : 0));
        CHECK(right[i] == ((a[i] & 0xe0) | (b[i] >> 3)));
        CHECK(full[i] == b[i]);
        CHECK(self[i] == ((a[i] & 0x80) | (a[i] >> 1)));
        CHECK(a[i] == bytes[4*i] && dup_tag[i] == (uint8_t)bits);
    }

    uint16x8_t x = pair.val[0], y = pair.val[1];
    uint16x8_t pos = vcgtzq_s16(vreinterpretq_s16_u16(x));
    uint16x8_t mask = vtstq_u16(x, y), max = vmaxq_u16(x, y);
    uint16x8_t z = vuzp2q_u16(x, y);
    uint16x8_t mix = vbslq_u16(z, x, y);
    uint16x8_t cat = vextq_u16(x, y, 5);
    uint16x8_t sum = vaddq_u16(x, y), diff = vsubq_u16(x, y);
    uint8x8_t hi = vshrn_n_u16(x, 8), mid = vshrn_n_u16(y, 4);
    uint8x8_t left = vsli_n_u8(vld1_u8(bytes), mid, 4);
    uint8x8_t first = vsli_n_u8(hi, mid, 0), last = vsli_n_u8(hi, mid, 7);
    uint8x8_t next = vshrn_n_u16(y, 1);
    uint8_t out[9] = {42};
    vst1_u8(out + 1, left);
    CHECK(out[0] == 42);
    for (int i = 0; i < 8; ++i) {
        CHECK(pos[i] == ((int16_t)x[i] > 0 ? 65535 : 0));
        CHECK(mask[i] == ((x[i] & y[i]) ? 65535 : 0));
        CHECK(max[i] == (x[i] > y[i] ? x[i] : y[i]));
        CHECK(z[i] == words[(i%4)*4+2+i/4]);
        CHECK(mix[i] == ((x[i] & z[i]) | (y[i] & ~z[i])));
        CHECK(cat[i] == (i < 3 ? x[i+5] : y[i-3]));
        CHECK(sum[i] == (uint16_t)(x[i]+y[i]) && diff[i] == (uint16_t)(x[i]-y[i]));
        CHECK(hi[i] == x[i] >> 8 && mid[i] == (uint8_t)(y[i] >> 4));
        CHECK(first[i] == mid[i] && last[i] == (uint8_t)((hi[i] & 127) | (mid[i] << 7)));
        CHECK(next[i] == (uint8_t)(y[i] >> 1));
        CHECK(out[i+1] == (uint8_t)((bytes[i] & 15) | (mid[i] << 4)));
    }

    uint64_t packed;
    memcpy(&packed, out+1, 8);
    CHECK(vget_lane_u64(vreinterpret_u64_u8(left), 0) == packed);
    uint64x2_t u = vreinterpretq_u64_u16(x);
    uint64x2_t v = vaddq_u64(u, vdupq_n_u64(bits));
    uint32x2_t lo = vmovn_u64(v), upper = vshrn_n_u64(v, 32);
    uint32x2_t shifted = vshrn_n_u64(v, 1);
    uint64x2_t down = vshrq_n_u64(v, 47);
    for (int i = 0; i < 2; ++i) {
        CHECK(v[i] == u[i]+bits && down[i] == (v[i] >> 47));
        CHECK(shifted[i] == (uint32_t)(v[i] >> 1));
        CHECK(lo[i] == (uint32_t)v[i] && upper[i] == v[i] >> 32);
    }
    uint32x4_t l = vreinterpretq_u32_u64(u), r = vreinterpretq_u32_u64(v);
    uint32x4x2_t split = vuzpq_u32(l, r);
    uint32x4_t product = vmulq_u32(l, r);
    uint16x4_t short_product = vshrn_n_u32(product, 13);
    uint16x4_t high_product = vshrn_n_u32(product, 2 * 8);
    uint32x2_t dup = vdup_n_u32((uint32_t)bits);
    CHECK(dup[0] == (uint32_t)bits && dup[1] == (uint32_t)bits);
    for (int i = 0; i < 4; ++i) {
        CHECK(split.val[0][i] == (i < 2 ? l[i*2] : r[i*2-4]));
        CHECK(split.val[1][i] == (i < 2 ? l[i*2+1] : r[i*2-3]));
        CHECK(product[i] == l[i]*r[i]);
        CHECK(high_product[i] == product[i] >> 16);
        CHECK(short_product[i] == (uint16_t)(product[i] >> 13));
    }
    return 0;
}
#endif

int main(void)
{
#if defined(__aarch64__) && defined(__ARM_NEON)
    uint8_t bytes[80], indices[16];
    uint16_t words[24];
    for (unsigned k = 0; k < 1024; ++k) {
        for (int j = 0; j < 80; ++j) bytes[j] = 79*j + 163*k;
        for (int j = 0; j < 16; ++j) indices[j] = k + j*37;
        for (int j = 0; j < 24; ++j) words[j] = (j*7591u + k*2953u) ^ (k << (j%8));
        words[k%24] = 0;
        words[(k+3)%24] = 0x8000;
        words[(k+7)%24] = 0xffff;
        int line = check(bytes + k%16, words + k%8, indices, UINT64_C(0xf731ed2900a7d4cd)*k);
        if (line) {
            printf("mismatch at line %d on input %u\n", line, k);
            return 1;
        }
    }
#endif
    puts("ok");
    return 0;
}
