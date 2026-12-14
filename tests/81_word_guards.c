#include <stddef.h>
#include <stdio.h>

#define KEEP __attribute__((noinline))
#define LIMIT 830325455u

// The addition carries iff its low word is below the AND or the OR.
// With XOR the high bit shared by both inputs changes the result.
KEEP void carries(unsigned *out, const unsigned *x, const unsigned *y, size_t n) {
    for (size_t i = 0; i < n; ++i)
        out[i] = (unsigned)(x[i] + y[i] < (x[i] | y[i]))
               | ((unsigned)(y[i] + x[i] >= (x[i] & y[i])) << 1)
               | ((unsigned)(x[i] + y[i] < (y[i] ^ x[i])) << 2)
               | ((unsigned)(x[i] + LIMIT < (x[i] ^ LIMIT)) << 3)
               | ((unsigned)(x[i] + LIMIT < (y[i] ^ LIMIT)) << 4);
}

KEEP void guarded(unsigned *out, const unsigned *x, const unsigned *y, size_t n) {
    for (size_t i = 0; i < n; ++i)
        out[i] = (((unsigned)(x[i] < LIMIT) ^ LIMIT)
                  ^ (unsigned)(y[i] + LIMIT < (x[i] ^ y[i])))
               & (unsigned)(x[i] == LIMIT);
}

KEEP void tests(unsigned *out, const unsigned *x, const unsigned *y, size_t n) {
    for (size_t i = 0; i < n; ++i)
        out[i] = ((unsigned)(0u - y[i] == 1555601639u)
                  & (unsigned)((unsigned)(x[i] < LIMIT) < y[i]))
               | ((unsigned)((((unsigned)(y[i] == x[i]) & (x[i] ^ 9u))
                               * (unsigned)(y[i] < x[i])) == y[i]) << 1)
               | ((unsigned)(((x[i] ^ 0x90314159u) >> 24)
                             < (unsigned)(x[i] < 0x90980000u)) << 2)
               | ((unsigned)(((x[i] ^ 0x90314159u) >> 24)
                             < (unsigned)(y[i] < 0x90980000u)) << 3);
}

KEEP void products(unsigned *out, const unsigned *x, const unsigned *y,
                   unsigned a, unsigned b, size_t n) {
    for (size_t i = 0; i < n; ++i)
        out[i] = (x[i] * a) * (y[i] * b) ^ (y[i] * b - b) * b;
}

// XOR and AND partition OR only when both operands match. Keep a
// near miss and a dynamic guard whose value changes between calls.
KEEP void pairs(unsigned *out, const unsigned *x, const unsigned *y,
                unsigned k, size_t n) {
    for (size_t i = 0; i < n; ++i)
        out[i] = (unsigned)((x[i] ^ y[i]) == (y[i] & x[i]))
               | ((unsigned)((y[i] | x[i]) != (x[i] ^ y[i])) << 1)
               | ((unsigned)((x[i] & y[i]) == (x[i] | y[i])) << 2)
               | ((unsigned)((x[i] ^ k) == (x[i] & y[i])) << 3)
               | ((unsigned)((x[i] << 31) == x[i]) << 4)
               | ((unsigned)((y[i] << 1) == x[i]) << 5);
}

KEEP unsigned impossible(const unsigned *x, unsigned k, size_t n) {
    unsigned acc = k;
    for (size_t i = 0; i < n; ++i)
        acc += ((unsigned)(x[i] == 0) * (unsigned)((k ^ 3u) == (3u & k))) << 6;
    return acc;
}

KEEP unsigned enabled(const unsigned *x, unsigned k, size_t n) {
    unsigned acc = k;
    for (size_t i = 0; i < n; ++i)
        acc += ((unsigned)(k < 7) * (unsigned)(x[i] == 0)) << 6;
    return acc;
}

// A complete vector prefix has even length. The scalar remainder can
// still contribute the fixed XOR, including when there was no prefix.
KEEP unsigned masked_xor(const unsigned *x, const unsigned *y, unsigned k, size_t n) {
    unsigned acc = k;
    for (size_t i = 0; i < n; ++i)
        acc ^= (((unsigned)(x[i] == y[i]) << 17) & (k << 16)) << 14;
    return acc;
}

KEEP unsigned shifted_xor(const unsigned *x, unsigned k, size_t n) {
    unsigned acc = k;
    for (size_t i = 0; i < n; ++i)
        acc ^= ((((x[i] << 11) ^ k) | (k >> 3)) >> 9);
    return acc;
}

KEEP unsigned subtract_test(const unsigned *x, const unsigned *y, unsigned k, size_t n) {
    unsigned acc = k;
    for (size_t i = 0; i < n; ++i)
        acc ^= (x[i] & LIMIT) - (unsigned)(y[i] == LIMIT);
    return acc;
}

KEEP void partition(unsigned *out, const unsigned *x, const unsigned *y, unsigned k, size_t n) {
    for (size_t i = 0; i < n; ++i)
        out[i] = ((x[i] ^ y[i]) + (y[i] & x[i]))
               ^ ((y[i] | x[i]) - (k + x[i]))
               ^ ((unsigned)(x[i] < y[i]) - (unsigned)(y[i] == k));
}

int main(void) {
    const unsigned edge[] = {0, 1, 2, ~0u, 0x80000000u, 0x7fffffffu, ~1u, LIMIT,
                             ~LIMIT, 0u - LIMIT, 0u - 1555601639u, 0x8fffffffu,
                             0x90000000u, 0x9097ffffu, 0x90980000u, 0x91000000u};
    unsigned x[256], y[256], out[257];
    const volatile unsigned *a = x, *b = y;
    for (unsigned i = 0; i < 256; ++i) {
        x[i] = edge[i % 16];
        y[i] = edge[i / 16];
    }
    for (size_t n = 0; n <= 256; ++n) {
        out[n] = 99;
        carries(out, x, y, n);
        if (out[n] != 99) return 1;
        for (size_t i = 0; i < n; ++i) {
            unsigned v = a[i], w = b[i];
            unsigned carry = ((unsigned long long)v + w) >> 32;
            unsigned expected = (carry ? 1u : 2u)
                              + 4u * (carry && !(v & w & 0x80000000u))
                              + 8u * (v > ~LIMIT) + 16u * (v + LIMIT < (w ^ LIMIT));
            if (out[i] != expected) return 2;
        }
        guarded(out, x, y, n);
        if (out[n] != 99) return 3;
        for (size_t i = 0; i < n; ++i)
            if (out[i] != (a[i] == LIMIT && b[i] <= ~LIMIT)) return 4;
        tests(out, x, y, n);
        if (out[n] != 99) return 5;
        for (size_t i = 0; i < n; ++i) {
            unsigned v = a[i], w = b[i];
            unsigned expected = (w == 2739365657u) + 2u * (w == 0)
                              + 4u * (v >= 0x90000000u && v < 0x90980000u)
                              + 8u * ((v >> 24) == 0x90 && w < 0x90980000u);
            if (out[i] != expected) return 6;
        }
        unsigned k = edge[n % 16], m = edge[(n + 3) % 16];
        products(out, x, y, k, m, n);
        if (out[n] != 99) return 7;
        for (size_t i = 0; i < n; ++i) {
            unsigned v = a[i], w = b[i];
            if (out[i] != (v * w * k * m ^ (w - 1) * m * m)) return 8;
        }
        pairs(out, x, y, k, n);
        if (out[n] != 99) return 9;
        unsigned count = 0;
        for (size_t i = 0; i < n; ++i) {
            unsigned v = a[i], w = b[i];
            unsigned expected = (v == 0 && w == 0) + 2u * ((v & w) != 0)
                              + 4u * (v == w) + 8u * ((v ^ k) == (v & w))
                              + 16u * (v == 0) + 32u * (w + w == v);
            if (out[i] != expected) return 10;
            count += !v;
        }
        if (impossible(x, k, n) != k) return 11;
        if (enabled(x, k, n) != k + (k < 7 ? count * 64 : 0)) return 12;
        unsigned masked = k, shifted = k, sub = k;
        partition(out, x, y, k, n);
        if (out[n] != 99) return 13;
        for (size_t i = 0; i < n; ++i) {
            unsigned v = a[i], w = b[i];
            if (v == w && (k & 2)) masked ^= 0x80000000u;
            shifted ^= (((v << 11) ^ k) | (k >> 3)) >> 9;
            sub ^= (v & LIMIT) - (w == LIMIT);
            if (out[i] != ((v | w) ^ ((w & ~v) - k)
                           ^ ((unsigned)(v < w) - (unsigned)(w == k)))) return 14;
        }
        if (masked_xor(x, y, k, n) != masked) return 15;
        if (shifted_xor(x, k, n) != shifted) return 16;
        if (subtract_test(x, y, k, n) != sub) return 17;
    }
    puts("word guards ok");
}
