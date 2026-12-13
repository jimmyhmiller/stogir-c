// Exercise packed arithmetic, scalar broadcasts and register constraints
// against independent scalar calculations on unaligned input and output.
#include <arm_neon.h>

typedef unsigned int words __attribute__((vector_size(16)));
typedef float floats __attribute__((vector_size(16)));
typedef double doubles __attribute__((vector_size(16)));

static __attribute__((noinline)) int bytes(const uint8_t *a, const uint8_t *b,
                                          uint8_t *out, unsigned int n)
{
    uint8x16_t x = vld1q_u8(a), y = vld1q_u8(b);
    uint8x16_t high = (uint8x16_t)((int8x16_t)x >> 7);
    uint8x16_t doubled = x << 1;
    uint8x16_t z = (doubled ^ (high & 27)) + (y - (uint8_t)n);
    uint8x16_t lo = vqtbx1q_u8(z, x, y);
    vst1q_u8(out, lo);
    vst1q_u8(out + 16, (uint8x16_t)vrev32q_u16((uint16x8_t)x));
    return vminvq_s8((int8x16_t)vceqq_u8(x, y));
}

static __attribute__((noinline)) words ints(words a, words b)
{
    return (a - b) ^ (words)((int32x4_t)a > (int32x4_t)b);
}

static __attribute__((noinline)) floats fp32(floats a, float x, floats b)
{
    return (a + x) * (b - 2.f) / 2.f;
}

static __attribute__((noinline)) doubles fp64(doubles a, double x, doubles b)
{
    return (a - x) / (b + 2.) * 4.;
}

static __attribute__((noinline)) unsigned count(const uint8_t *s, unsigned n)
{
    unsigned total = 0;
    for (unsigned i = 0; i < n; ++i) total += s[i] == 0;
    return total;
}

int main(void)
{
    uint8_t a[283], b[283], out[34];
    for (int i = 0; i < 283; ++i) {
        a[i] = i % 7 == 0 ? 0 : 17 * i;
        b[i] = (i * 11) & 31;
    }
    for (unsigned i = 1; i <= 256; ++i) {
        int any = 0;
        int r = bytes(a + i, b + i, out + 1, i);
        for (int j = 0; j < 16; ++j) {
            unsigned x = a[i + j], y = b[i + j];
            if (x == y) any = -1;
            uint8_t z = ((x * 2) ^ (x >= 128 ? 27 : 0)) + y - i;
            if (out[1 + j] != (y < 16 ? a[i + y] : z)) return 1;
            if (out[17 + j] != a[i + (j ^ 2)]) return 2;
        }
        if (r != any) return 3;
        if (count(a, i) != (i + 6) / 7) return 4;
    }
    words w = ints((words){0, 9, 7, -1}, (words){1, 0, 7, 1});
    if (w[0] != ~0u || w[1] != ~9u || w[2] || w[3] != ~1u) return 5;
    floats f = fp32((floats){0, 1, 2, 3}, 1, (floats){4, 6, 8, 10});
    if (f[0] != 1 || f[1] != 4 || f[2] != 9 || f[3] != 16) return 6;
    doubles d = fp64((doubles){1, 9}, 3, (doubles){0, 2});
    if (d[0] != -4 || d[1] != 6) return 7;
    return 0;
}
