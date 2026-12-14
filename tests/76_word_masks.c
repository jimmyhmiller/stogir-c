#include <stddef.h>
#include <stdio.h>

#define KEEP __attribute__((noinline))

// The bounds straddle 2^32. The low word of the difference is large,
// while adding two comparisons can set the carry bit but no higher bit.
KEEP unsigned bounds(const unsigned *x, const unsigned *y, size_t n) {
    unsigned acc = 9;
    for (size_t i = 0; i < n; ++i)
        acc += (unsigned)(((x[i] >> 17) - 747813544u) < (y[i] & 747813544u))
             + (((unsigned)(x[i] < 4u) + (unsigned)(y[i] > 2u)) >> 1)
             + (unsigned)(((x[i] | 0x80000000u) + 1u) < (x[i] & 7u));
    return acc;
}

// Complementary comparisons and near misses. A subset can be strictly
// smaller or equal. Either word in the final tests can be larger.
KEEP void subsets(unsigned *out, const unsigned *x, const unsigned *y,
                  unsigned mask, size_t n) {
    for (size_t i = 0; i < n; ++i)
        out[i] = (unsigned)((x[i] | mask) < (mask & x[i]))
               | ((unsigned)((x[i] & mask) < x[i]) << 1)
               | ((unsigned)((y[i] | mask) >= (mask & y[i])) << 2)
               | ((unsigned)(x[i] <= (mask | x[i])) << 3)
               | ((unsigned)((x[i] | mask) < y[i]) << 4)
               | ((unsigned)((x[i] & mask) > y[i]) << 5);
}

KEEP unsigned tests(const unsigned *x, const unsigned *y, unsigned mask, size_t n) {
    unsigned acc = 0;
    for (size_t i = 0; i < n; ++i)
        acc += ((unsigned)(x[i] < y[i]) & (unsigned)(y[i] == x[i]))
             | (((unsigned)(x[i] > y[i]) ^ (unsigned)(y[i] > x[i])) << 1)
             | (((unsigned)(x[i] <= y[i]) | (unsigned)(x[i] > y[i])) << 2)
             | (((unsigned)(x[i] >= y[i]) & (unsigned)(mask != x[i])) << 3)
             | (((x[i] & 4u) | (y[i] | 4u)) << 5);
    return acc;
}

KEEP unsigned gated(const unsigned *x, unsigned mask, size_t n) {
    unsigned acc = mask;
    for (size_t i = 0; i < n; ++i)
        acc += (unsigned)((x[i] + mask) < x[i]) & mask;
    return acc;
}

KEEP unsigned cancel(const unsigned *x, const unsigned *y, unsigned seed, size_t n) {
    unsigned acc = seed;
    for (size_t i = 0; i < n; ++i)
        acc ^= ((x[i] - seed) - (x[i] - 89668556u))
             ^ ((x[i] + y[i]) - (x[i] - seed))
             ^ ((y[i] ^ x[i]) ^ (seed ^ y[i]))
             ^ ((x[i] + seed) - (y[i] - seed));
    return acc;
}

KEEP unsigned shifted(const unsigned *x, const unsigned *y, unsigned seed, size_t n) {
    unsigned acc = 0;
    for (size_t i = 0; i < n; ++i)
        acc += (((x[i] + x[i]) ^ seed) & (unsigned)(seed < y[i]))
             + (((x[i] << 17) - y[i]) << 16)
             + ((y[i] >> 21) >> 11)
             + (((x[i] >> 2) >> 1) * 16u)
             + (((unsigned)(seed == y[i]) << 13) * x[i]);
    return acc;
}

int main(void) {
    const unsigned edge[] = {0, 1, 2, 3, 7, 0x7fffffffu, 0x80000000u, ~1u, ~0u};
    unsigned x[80], y[80], out[80];
    const volatile unsigned *a = x, *b = y;
    for (unsigned i = 0; i < 80; ++i) {
        x[i] = i % 2 ? i * 0x85ebca6bu : edge[i % 9];
        y[i] = i % 3 ? edge[(i + 4) % 9] : i * 0xc2b2ae35u;
    }
    for (size_t n = 0; n <= 77; ++n) {
        for (unsigned j = 0; j < 9; ++j) {
            unsigned m = edge[j], sum = 9, fold = m, scaled = 0, flags = 0, count = m;
            out[n] = 123;
            subsets(out, x, y, m, n);
            if (out[n] != 123) return 1;
            for (size_t i = 0; i < n; ++i) {
                unsigned v = a[i], w = b[i];
                sum += (unsigned)(v < 4 && w > 2) + (unsigned)((v & 0x7fffffffu) == 0x7fffffffu);
                unsigned expected = 12u + 2u * ((v & m) != v)
                                  + 16u * ((v | m) < w) + 32u * ((v & m) > w);
                if (out[i] != expected) return 2;
                flags += 4u + 2u * (v != w) + 8u * (v >= w && m != v) + ((w | 4u) << 5);
                count += (m & 1u) && v > ~m;
                fold ^= (89668556u - m) ^ (w + m) ^ (v ^ m) ^ (v - w + 2u * m);
                scaled += ((m & 1u) && m < w) + ((0u - w) << 16)
                        + ((v >> 3) << 4) + (w == m ? v << 13 : 0u);
            }
            if (bounds(x, y, n) != sum) return 3;
            if (cancel(x, y, m, n) != fold) return 4;
            if (shifted(x, y, m, n) != scaled) return 5;
            if (tests(x, y, m, n) != flags) return 6;
            if (gated(x, m, n) != count) return 7;
        }
    }
    puts("word masks ok");
}
