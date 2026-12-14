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

// Negating the ordering test must preserve equality as a distinct case.
KEEP void inverted(unsigned *out, const unsigned *x, const unsigned *y, size_t n) {
    for (size_t i = 0; i < n; ++i)
        out[i] = (unsigned)(0u == (unsigned)(y[i] < x[i]))
               | (((unsigned)(x[i] <= y[i]) ^ 1u) << 1)
               | ((unsigned)((unsigned)(x[i] > y[i]) != 1u) << 2)
               | ((unsigned)((unsigned)(x[i] >= y[i]) == 0u) << 3)
               | (((unsigned)(x[i] == y[i]) ^ 1u) << 4)
               | ((unsigned)((unsigned)(x[i] != y[i]) == 0u) << 5);
}

KEEP unsigned selected(const unsigned *x, const unsigned *y, unsigned m, size_t n) {
    unsigned acc = m;
    for (size_t i = 0; i < n; ++i)
        acc += x[i] * (((unsigned)(y[i] != 0) & (unsigned)(x[i] <= m))
                      ^ (unsigned)(m < (unsigned)(x[i] == y[i])));
    return acc;
}

KEEP unsigned product(const unsigned *x, const unsigned *y, unsigned m, size_t n) {
    unsigned acc = m;
    for (size_t i = 0; i < n; ++i)
        acc *= (unsigned)(x[i] <= m) | (unsigned)(y[i] > (m ^ 3u));
    return acc;
}

KEEP void clear_high(unsigned *out, const unsigned *x, const unsigned *y, size_t n) {
    for (size_t i = 0; i < n; ++i)
        out[i] = ((unsigned)(x[i] != 0) * (unsigned)(y[i] < x[i])) >> 5;
}

KEEP size_t fill_bytes(unsigned *out, size_t start, size_t end) {
    size_t i;
    for (i = start; i < end; ++i)
        out[i] = 0x81818181u;
    return i;
}

KEEP void scaled_words(unsigned *out, const unsigned *x, unsigned m, unsigned n, size_t end) {
    for (size_t i = 0; i < end; ++i)
        out[i] = n * (x[i] * m);
}

KEEP void between(unsigned *out, const unsigned *x, size_t n) {
    for (size_t i = 0; i < n; ++i)
        out[i] = x[i] != 0 && x[i] < 2;
}

KEEP void outside(unsigned *out, const unsigned *x, size_t n) {
    for (size_t i = 0; i < n; ++i)
        out[i] = x[i] < 0x80000000u || x[i] > 0x80000000u;
}

/* The second comparison can use a different pointer only on the
   taken path. Reading it eagerly can access memory outside an array. */
KEEP void conditional_read(unsigned *out, const unsigned *x, const unsigned *y, size_t n) {
    for (size_t i = 0; i < n; ++i)
        out[i] = x[i] != 0 && y[i] < 2;
}

KEEP void ordered_tests(unsigned *out, const unsigned *x, const unsigned *y, size_t n) {
    for (size_t i = 0; i < n; ++i)
        out[i] = (unsigned)((unsigned)(x[i] < y[i]) < (unsigned)(x[i] == y[i]))
               | ((unsigned)(x[i] < (unsigned)(y[i] == x[i])) << 1)
               | ((unsigned)((unsigned)(x[i] < 123) < x[i]) << 2)
               | ((unsigned)((unsigned)(x[i] == 0) < x[i]) << 3);
}

// Only three low bits reach the left shift. The second mask still
// needs contributions from the low bits between its selected bits.
KEEP void discarded(unsigned *out, const unsigned *x, const unsigned *y, size_t n) {
    for (size_t i = 0; i < n; ++i)
        out[i] = ((x[i] + 3673676673u * y[i]) << 29)
               | ((x[i] + 0xffff0002u * y[i]) & 0xaaaau);
}

KEEP void predicates(unsigned *out, const unsigned *x, const unsigned *y,
                     unsigned m, size_t n) {
    for (size_t i = 0; i < n; ++i)
        out[i] = (unsigned)(x[i] * (unsigned)(y[i] < x[i]) == y[i])
               | ((unsigned)((y[i] >> 31) < (unsigned)(y[i] < 3863205502u)) << 1)
               | (((unsigned)(x[i] == 7) & (unsigned)(m <= x[i])) << 2)
               | (((unsigned)(x[i] != 3) | (unsigned)(x[i] < m)) << 3)
               | ((unsigned)((x[i] >> 1) < (unsigned)(y[i] < 1u)) << 4)
               | ((unsigned)(x[i] * (unsigned)(y[i] < x[i]) == m) << 5);
}

KEEP void shift_runs(unsigned *out, const unsigned *x, const unsigned *y, size_t n) {
    for (size_t i = 0; i < n; ++i)
        out[i] = (((x[i] >> 6) << 30) >> 26)
               | ((unsigned)((unsigned)(y[i] << 8) >> 12) << 10)
               | (((x[i] << 13) >> 31) >> 1);
}

// A one-bit selector can use a mask. Retain the high bits of an
// arbitrary word in a disjunction and the second bit in a product.
KEEP void selectors(unsigned *out, const unsigned *x, const unsigned *y,
                    unsigned m, size_t n) {
    for (size_t i = 0; i < n; ++i)
        out[i] = ((x[i] | m) & (unsigned)(x[i] == 0))
               ^ ((y[i] | m) | (unsigned)(y[i] != 1))
               ^ ((x[i] & (unsigned)(x[i] < y[i])) * 1845068322u)
               ^ (y[i] * (x[i] & 3u))
               ^ (x[i] * ((y[i] & 0x4fffffffu) >> 30));
}

KEEP void wrapped(unsigned *out, const unsigned *x, const unsigned *y,
                  unsigned m, size_t n) {
    for (size_t i = 0; i < n; ++i)
        out[i] = (unsigned)(x[i] + m < x[i])
               | ((unsigned)(x[i] > m + x[i]) << 1)
               | ((unsigned)(x[i] - m <= x[i]) << 2)
               | ((unsigned)(y[i] < y[i] - x[i]) << 3)
               | ((unsigned)(y[i] + x[i] >= y[i]) << 4)
               | ((unsigned)(x[i] - y[i] > y[i]) << 5);
}

// Check both orders at an aligned boundary. The low two bits cannot
// change the order, but they affect equality and can cause a carry.
KEEP void boundaries(unsigned *out, const unsigned *x, const unsigned *y,
                     unsigned m, size_t n) {
    for (size_t i = 0; i < n; ++i)
        out[i] = (unsigned)(((x[i] & (unsigned)(m == 0)) ^ y[i]) < 4u)
               | ((unsigned)(3u < ((x[i] & 3u) ^ y[i])) << 1)
               | ((unsigned)(((x[i] & 7u) ^ y[i]) <= 3u) << 2)
               | ((unsigned)(((x[i] & 3u) + y[i]) >= 4u) << 3)
               | ((unsigned)(((x[i] & 3u) ^ y[i]) == 4u) << 4)
               | ((unsigned)((unsigned)(x[i] == y[i]) < (unsigned)(x[i] == 1u)) << 5)
               | (((unsigned)(y[i] == 2u) & (unsigned)(x[i] != y[i])) << 6);
}

int main(void) {
    static const unsigned zeros[80] = {0};
    const unsigned edge[] = {0, 1, 2, 3, 7, 0x7fffffffu, 0x80000000u, ~1u, ~0u};
    unsigned x[80], y[80], out[80];
    const volatile unsigned *a = x, *b = y;
    for (unsigned i = 0; i < 80; ++i) {
        x[i] = i % 2 ? i * 0x85ebca6bu : edge[i % 9];
        y[i] = i % 3 ? edge[(i + 4) % 9] : i * 0xc2b2ae35u;
    }
    for (size_t n = 0; n <= 77; ++n) {
        out[n] = 123;
        shift_runs(out, x, y, n);
        if (out[n] != 123) return 23;
        for (size_t i = 0; i < n; ++i)
            if (out[i] != (((a[i] & 0xc0u) >> 2) | ((b[i] & 0xfffff0u) << 6)))
                return 24;
        discarded(out, x, y, n);
        if (out[n] != 123) return 21;
        for (size_t i = 0; i < n; ++i) {
            unsigned v = a[i], w = b[i];
            if (out[i] != (((v + w) << 29) | ((v + 2u * w) & 0xaaaau))) return 22;
        }
        conditional_read(out, zeros, NULL, n);
        for (size_t i = 0; i < n; ++i)
            if (out[i] != 0) return 16;
        between(out, x, n);
        for (size_t i = 0; i < n; ++i)
            if (out[i] != (a[i] == 1)) return 17;
        outside(out, x, n);
        for (size_t i = 0; i < n; ++i)
            if (out[i] != (a[i] != 0x80000000u)) return 18;
        ordered_tests(out, x, y, n);
        if (out[n] != 123) return 19;
        for (size_t i = 0; i < n; ++i) {
            unsigned v = a[i], w = b[i];
            if (out[i] != (v == w) + 2u * ((v | w) == 0) + 4u * (v > 1) + 8u * (v != 0))
                return 20;
        }
        for (unsigned j = 0; j < 9; ++j) {
            unsigned m = edge[j], sum = 9, fold = m, scaled = 0, flags = 0, count = m;
            out[n] = 123;
            selectors(out, x, y, m, n);
            if (out[n] != 123) return 27;
            for (size_t i = 0; i < n; ++i) {
                unsigned v = a[i], w = b[i];
                unsigned expected = (v ? 0u : m & 1u) ^ (w | m | (w != 1))
                                  ^ ((v < w && (v & 1u)) ? 1845068322u : 0u)
                                  ^ (w * (v % 4u)) ^ ((w & 0x40000000u) ? v : 0u);
                if (out[i] != expected) return 28;
            }
            wrapped(out, x, y, m, n);
            if (out[n] != 123) return 29;
            for (size_t i = 0; i < n; ++i) {
                unsigned v = a[i], w = b[i];
                unsigned expected = 3u * (v > ~m) + 4u * (v >= m) + 8u * (w < v)
                                  + 16u * (v <= ~w) + 32u * (v - w > w);
                if (out[i] != expected) return 30;
            }
            boundaries(out, x, y, m, n);
            if (out[n] != 123) return 31;
            for (size_t i = 0; i < n; ++i) {
                unsigned v = a[i], w = b[i];
                unsigned expected = (w < 4) + 2u * (w >= 4)
                                  + 4u * ((w ^ (v & 7)) < 4) + 8u * (w + (v & 3) >= 4)
                                  + 16u * ((w ^ (v & 3)) == 4) + 32u * (v == 1 && w != 1)
                                  + 64u * (w == 2 && v != 2);
                if (out[i] != expected) return 32;
            }
            predicates(out, x, y, m, n);
            if (out[n] != 123) return 25;
            for (size_t i = 0; i < n; ++i) {
                unsigned v = a[i], w = b[i];
                unsigned expected = ((v | w) == 0) + 2u * (w < 0x80000000u)
                                  + 4u * (v == 7 && m <= 7) + 8u * (v != 3 || 3 < m)
                                  + 16u * (v < 2 && !w) + 32u * ((w < v ? v : 0u) == m);
                if (out[i] != expected) return 26;
            }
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
            inverted(out, x, y, n);
            unsigned total = m, kept = m;
            for (size_t i = 0; i < n; ++i) {
                unsigned v = a[i], w = b[i];
                if (out[i] != (v == w ? 37u : v < w ? 29u : 18u)) return 8;
                if ((w != 0 && v <= m) != (m == 0 && v == w)) total += v;
                if (v > m && w <= (m ^ 3u)) kept = 0;
            }
            if (selected(x, y, m, n) != total) return 9;
            if (product(x, y, m, n) != kept) return 10;
            scaled_words(out, x, m, m + 1, n);
            for (size_t i = 0; i < n; ++i)
                if (out[i] != a[i] * m * (m + 1)) return 11;
            clear_high(out, x, y, n);
            if (out[n] != 123) return 12;
            for (size_t i = 0; i < n; ++i)
                if (out[i] != 0) return 13;
            if (fill_bytes(out, j, n) != (n > j ? n : j) || out[n] != 123) return 14;
            for (size_t i = 0; i < n; ++i)
                if (out[i] != (i < j ? 0 : 0x81818181u)) return 15;
        }
    }
    puts("word masks ok");
}
