// A small constant trip count can become visible through sizeof.
// Evaluate helper arguments and loop updates exactly once, including
// when the condition looks constant but has a side effect.
#include <stdio.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

typedef uint32_t words __attribute__((vector_size(16)));

static inline __attribute__((always_inline)) words get(const unsigned char *p)
{
    words v;
    __builtin_memcpy(&v, p, sizeof v);
    return v;
}

static inline __attribute__((always_inline)) words mix(words x, words y)
{
    return (x + y) ^ y;
}

static __attribute__((noinline)) size_t constant(words *dst, const unsigned char *p, int *calls)
{
    size_t i;
    for (i = 0; i < 64 / sizeof(words); i++) {
        words a = get(p + i * sizeof(words));
        dst[i] = mix(a, dst[(*calls)++]);
    }
    return i;
}

static __attribute__((noinline)) int observed(words *dst, int *calls)
{
    int i;
    for (i = 0; i < (++*calls, 16 / sizeof(uint32_t)); i++)
        dst[i] = mix(dst[i], dst[i]);
    return i;
}

int main(void)
{
    words v[4];
    unsigned char bytes[80];
    uint32_t expected[16];
    for (int i = 0; i < 80; ++i) bytes[i] = (unsigned char)(i * 31 + 17);
    for (int off = 0; off < 16; ++off) {
        memcpy(v, bytes, sizeof v);
        for (int j = 0; j < 16; ++j) {
            uint32_t x, y;
            memcpy(&x, bytes + 4*j + off, 4);
            memcpy(&y, bytes + 4*j, 4);
            expected[j] = (x + y) ^ y;
        }
        int n = 0;
        if (constant(v, bytes + off, &n) != 4 || n != 4 || memcmp(v, expected, 64)) return 1;
        for (int j = 0; j < 16; ++j) expected[j] ^= 2u * expected[j];
        n = 0;
        if (observed(v, &n) != 4 || n != 5 || memcmp(v, expected, 64)) return 2;
    }
    puts("ok");
    return 0;
}
