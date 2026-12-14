#include <stddef.h>
#include <stdio.h>

#define KEEP __attribute__((noinline))

// The comparison is loop invariant. Both exits must leave i and acc
// exactly as the scalar loop would, including when end is below first.
KEEP unsigned gated_sum(const unsigned *x, const unsigned *y, unsigned seed,
                         size_t first, size_t end, size_t *after) {
    unsigned acc = seed;
    size_t i;
    for (i = first; i < end; ++i)
        acc += (((x[i] * seed) * y[i]) >> 29) * (unsigned)(seed == 149686993u);
    *after = i;
    return acc;
}

KEEP unsigned scaled_sum(const unsigned *x, unsigned scale, unsigned mask, size_t n) {
    unsigned acc = 9;
    for (size_t i = 0; i < n; ++i)
        acc += (unsigned)(mask < scale) * (x[i] ^ mask) * (scale + 3u)
             * (unsigned)(scale != 7u);
    return acc;
}

KEEP unsigned product(const unsigned *x, unsigned seed, size_t n) {
    unsigned acc = 13;
    for (size_t i = 0; i < n; ++i)
        acc *= (unsigned)((x[i] & 0u) < seed);
    return acc;
}

KEEP void masks(unsigned *dst, const unsigned *x, const unsigned *y, size_t n) {
    for (size_t i = 0; i < n; ++i)
        dst[i] = ((x[i] & y[i]) & (unsigned)(x[i] == 6u))
               | (((x[i] | y[i]) & (unsigned)(x[i] == 7u)) << 2)
               | ((unsigned)(((x[i] << 1) & y[i]) == 3u) << 4)
               | ((unsigned)(((x[i] << 1) & y[i]) == 2u) << 5)
               | ((x[i] * 31u) << 31);
}

KEEP void multiples(unsigned *dst, const unsigned *x, const unsigned *y, size_t n) {
    for (size_t i = 0; i < n; ++i)
        dst[i] = ((x[i] << 9) - 256u) * (y[i] << 24);
    for (size_t i = 0; i < n; ++i)
        dst[i] |= ((x[i] << 8) + 256u) * (y[i] << 23);
}

KEEP void equalities(unsigned *dst, const unsigned *x, const unsigned *y, size_t n) {
    for (size_t i = 0; i < n; ++i)
        dst[i] = x[i] * (unsigned)(x[i] != 0u)
               ^ y[i] * (unsigned)(0u == y[i])
               ^ ((unsigned)(x[i] - y[i] == x[i]) << 3)
               ^ ((unsigned)(y[i] != x[i] + y[i]) << 5)
               ^ ((unsigned)(((x[i] & 3u) << 30) == 0u) << 7)
               ^ ((unsigned)((x[i] << 1) == 0u) << 9)
               ^ ((unsigned)((y[i] & 1u) != 1u) << 11);
}

KEEP unsigned below(const unsigned *x, unsigned seed, size_t n) {
    unsigned sum = 0;
    for (size_t i = 0; i < n; ++i)
        sum += (unsigned)(x[i] < (unsigned)(seed > 7u));
    return sum;
}

int main(void) {
    const unsigned seeds[] = {0, 1, 7, 149686993, 0x80000000u, ~0u};
    unsigned x[72], y[72], out[72];
    const volatile unsigned *a = x, *b = y;
    for (unsigned i = 0; i < 72; ++i) {
        x[i] = i % 3 == 0 ? 6u : i % 3 == 1 ? 7u : i * 0x85ebca6bu;
        y[i] = i % 2 ? ~0u : i * 0xc2b2ae35u;
    }
    x[0] = 0;
    x[1] = 0x80000000u;
    x[2] = 1;
    for (size_t n = 0; n <= 70; ++n) {
        for (unsigned j = 0; j < sizeof seeds / sizeof seeds[0]; ++j) {
            unsigned seed = seeds[j], sum = seed, scaled = 9;
            size_t after;
            if (seed == 149686993u)
                for (size_t i = 2; i < n; ++i) sum += (a[i] * seed * b[i]) >> 29;
            if (gated_sum(x, y, seed, 2, n, &after) != sum || after != (n < 2 ? 2 : n)) return 1;
            if (seed > 1 && seed != 7)
                for (size_t i = 0; i < n; ++i) scaled += (a[i] ^ 1u) * (seed + 3u);
            if (scaled_sum(x, seed, 1, n) != scaled) return 2;
            if (product(x, seed, n) != (n && !seed ? 0u : 13u)) return 3;
            if (below(x, seed, n) != (unsigned)(n && seed > 7u)) return 7;
        }
        out[n] = 17;
        masks(out, x, y, n);
        for (size_t i = 0; i < n; ++i) {
            unsigned v = a[i];
            unsigned expect = (v == 7 ? 4u : 0u) | (((v << 1) & b[i]) == 2 ? 32u : 0u)
                            | (v << 31);
            if (out[i] != expect) return 4;
        }
        multiples(out, x, y, n);
        for (size_t i = 0; i < n; ++i)
            if (out[i] != (((a[i] + 1) & b[i]) << 31)) return 5;
        equalities(out, x, y, n);
        for (size_t i = 0; i < n; ++i) {
            unsigned v = a[i], w = b[i];
            unsigned expect = v ^ (w ? 0u : 8u) ^ (v ? 32u : 0u)
                            ^ (v % 4 ? 0u : 128u) ^ (v & 0x7fffffffu ? 0u : 512u)
                            ^ (w % 2 ? 0u : 2048u);
            if (out[i] != expect) return 8;
        }
        if (out[n] != 17) return 6;
    }
    puts("word factors passed");
    return 0;
}
