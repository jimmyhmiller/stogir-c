#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#define KEEP __attribute__((noinline))

KEEP size_t mix(unsigned *dst, const unsigned *src, size_t first, size_t end) {
    size_t i;
    for (i = first; i < end; ++i)
        dst[i] = (dst[i] << 5) ^ (dst[i] >> 3u) ^ src[i];
    return i;
}

KEEP void masks(unsigned *dst, const unsigned *x, const unsigned *y,
                const unsigned *z, unsigned seed, int n) {
    for (int i = 0; i < n; i++)
        dst[i] = ((x[i] + seed) | y[i]) & ((z[i] - 1u) ^ (unsigned)(x[i] == y[i]));
    for (int i = 0; i < n; i++)
        dst[i] <<= 31u;
    for (int i = 0; i < n; i++)
        dst[i] >>= 31;
}

KEEP unsigned accumulate(const unsigned *x, size_t n, unsigned total) {
    for (size_t i = 0; i < n; ++i)
        total += x[i] << 13u;
    return total;
}

KEEP unsigned parity(const unsigned *x, const unsigned *y, int n, unsigned seed) {
    for (int i = 0; i < n; ++i)
        seed = seed ^ (x[i] + y[i]);
    return seed;
}

KEEP unsigned product(const unsigned *x, size_t n, unsigned seed) {
    for (size_t i = 0; i < n; ++i) seed *= x[i];
    return seed;
}

KEEP unsigned mixed_product(const unsigned *x, const unsigned *y, int n, unsigned seed) {
    for (int i = 0; i < n; ++i) seed ^= x[i] * y[i];
    return seed;
}

KEEP void scale(unsigned *dst, const unsigned *src, size_t n) {
    for (size_t i = 0; i < n; ++i) dst[i] *= src[i];
}

KEEP unsigned all_equal(const unsigned *x, const unsigned *y, size_t n, unsigned seed) {
    for (size_t i = 0; i < n; ++i) seed *= (unsigned)(x[i] == y[i]);
    return seed;
}

KEEP unsigned bit_folds(const unsigned *x, const unsigned *y, size_t n, unsigned seed) {
    unsigned a = seed, b = seed, c = seed;
    for (size_t i = 0; i < n; ++i) a &= x[i] | 0xaaaaaaaau;
    for (size_t i = 0; i < n; ++i) b = (y[i] & 0x11111111u) | b;
    for (size_t i = 0; i < n; ++i) c &= (unsigned)(x[i] == y[i]);
    return a ^ b ^ c;
}

KEEP void filtered(unsigned *dst, const unsigned *x, const unsigned *y, size_t n) {
    for (size_t i = 0; i < n; ++i) dst[i] = x[i] * (unsigned)(x[i] >= y[i]);
}

KEEP void even_mask(unsigned *dst, const unsigned *x, size_t n, unsigned seed) {
    for (size_t i = 0; i < n; ++i)
        dst[i] = (x[i] & (unsigned)(x[i] == 0x80000002u)) - seed;
}

KEEP void odd_mask(unsigned *dst, const unsigned *x, size_t n) {
    for (size_t i = 0; i < n; ++i)
        dst[i] = (unsigned)(0x80000001u == x[i]) & x[i];
}

KEEP void other_masks(unsigned *dst, const unsigned *x, const unsigned *y, size_t n) {
    for (size_t i = 0; i < n; ++i)
        dst[i] = (y[i] & (unsigned)(x[i] == 0x80000002u))
               | ((x[i] & (unsigned)(x[i] != 0x80000002u)) << 1)
               | ((14u & (unsigned)(x[i] > y[i])) << 2)
               | ((13u & (unsigned)(x[i] < y[i])) << 3);
}

KEEP unsigned nonzero(const unsigned *x, size_t n) {
    unsigned odd = 0, even = 0, other = 0;
    for (size_t i = 0; i < n; ++i) odd += 0u < (x[i] * 31u);
    for (size_t i = 0; i < n; ++i) even += (x[i] * 6u) > 0u;
    for (size_t i = 0; i < n; ++i) other += (x[i] * 31u) == 31u;
    return odd + 113u * even + 13001u * other;
}

KEEP void nested(unsigned *dst, const unsigned *x, const unsigned *y, size_t n) {
    for (size_t i = 0; i < n; ++i)
        dst[i] = (unsigned)((unsigned)(x[i] < y[i]) < 2u)
               | ((unsigned)((unsigned)(x[i] == y[i]) < 1u) << 1)
               | ((unsigned)(1u >= (unsigned)(x[i] < y[i])) << 2)
               | ((unsigned)(x[i] * 31u <= 0u) << 3)
               | ((unsigned)(0u >= 6u * x[i]) << 4)
               | ((unsigned)(x[i] > 0u) << 5);
}

KEEP unsigned compare(const unsigned *x, const unsigned *y, size_t n, unsigned seed) {
    unsigned a = 0, b = 0, c = 0, d = 0, e = 0, f = 0;
    for (size_t i = 0; i < n; i++) a += (unsigned)(x[i] == seed);
    for (size_t i = 0; i < n; i++) b += x[i] != y[i];
    for (size_t i = 0; i < n; i++) c += x[i] < y[i];
    for (size_t i = 0; i < n; i++) d += x[i] <= seed;
    for (size_t i = 0; i < n; i++) e += x[i] > seed;
    for (size_t i = 0; i < n; i++) f += x[i] >= 0x80000000u;
    return a + 3*b + 11*c + 23*d + 47*e + 97*f;
}

/* Reading the running accumulator or a volatile object rules out regrouping.
 * A shift of a signed value must keep its implementation-defined sign fill. */
KEEP unsigned recurrence(const unsigned *x, int n, unsigned s) {
    for (int i = 0; i < n; ++i)
        s += s ^ x[i];
    return s;
}
KEEP void signed_shift(unsigned *dst, const int *x, size_t n) {
    for (size_t i = 0; i < n; ++i) dst[i] = (unsigned)(x[i] >> 1);
}
KEEP unsigned observed(const volatile unsigned *x, size_t n) {
    unsigned total = 0;
    for (size_t i = 0; i < n; ++i) total += x[i] << 1;
    return total;
}

KEEP void selected_bits(unsigned *dst, const unsigned *x, size_t n) {
    for (size_t i = 0; i < n; ++i)
        dst[i] = (((x[i] | 0x70000u) >> 16) << 29)
               | ((unsigned)((x[i] << 1) < x[i]) << 8)
               | ((unsigned)((x[i] >> 17) < x[i]) << 7)
               | ((unsigned)(x[i] < (x[i] == 5u)) << 6)
               | ((unsigned)(x[i] < (x[i] == 0u)) << 5)
               | ((unsigned)((x[i] >> 24) < 255u) << 4)
               | ((unsigned)((x[i] >> 24) < 256u) << 3)
               | ((unsigned)(x[i] * 0xfffffffdu == 0x7ffffffdu) << 2)
               | ((unsigned)(x[i] * 6u == 6u) << 1)
               | ((unsigned)(x[i] == 1u) << 31 >> 31);
}

KEEP size_t reductions(const unsigned *x, size_t first, size_t end, unsigned seed, unsigned *out) {
    unsigned a = seed, b = seed, c = seed, d = seed, e = seed, f = seed;
    size_t i;
    for (i = first; i < end; ++i) a += x[i] * seed * 31u;
    for (i = first; i < end; ++i) b *= ((x[i] & 0x44441111u) >> 26) >> 4;
    for (i = first; i < end; ++i) c *= x[i] << 1;
    for (i = first; i < end; ++i) d *= x[i] << 2;
    for (i = first; i < end; ++i) e += (x[i] ^ x[i]) + 1u;
    for (i = first; i < end; ++i) f ^= (unsigned)((x[i] >> 8) < 0x1000000u);
    out[0] = a; out[1] = b; out[2] = c; out[3] = d; out[4] = e; out[5] = f;
    return i;
}

int main(void) {
    unsigned buf[128], x[128], y[128], z[128], odd[128], marked[128];
    int signed_input[128];
    volatile unsigned ref[128];
    if (mix(NULL, NULL, SIZE_MAX, 15) != SIZE_MAX) return 1;
    if (reductions(NULL, SIZE_MAX, 15, 7, buf) != SIZE_MAX) return 22;
    for (int i = 0; i < 6; ++i) if (buf[i] != 7) return 23;
    for (int i = 0; i < 128; ++i) {
        x[i] = i % 7 ? i * 0x90210debu : 0x80000001u;
        if (i % 13 == 1) x[i] = 0x80000002u;
        if (i % 17 == 2) x[i] = 0x80000000u;
        if (i % 17 == 3) x[i] = 0;
        if (i % 17 == 4) x[i] = 1;
        if (i % 17 == 5) x[i] = ~0u;
        y[i] = i % 5 ? ~x[i] : x[i];
        z[i] = 1u + (i ^ x[i]);
        odd[i] = x[i] | 1u;
        marked[i] = odd[i] | 0x40000000u;
        if (i == 37) marked[i] &= ~0x40000000u;
        signed_input[i] = i - 63;
    }
    for (int delta = -19; delta <= 19; ++delta) {
        for (size_t n = 0; n <= 71; ++n) {
            for (int j = 0; j < 128; ++j) buf[j] = ref[j] = x[j];
            int start = 20 + delta;
            size_t i;
            for (i = n % 7; i < n; ++i)
                ref[start+i] = (ref[start+i] << 5) ^ (ref[start+i] >> 3) ^ ref[20+i];
            if (mix(buf + start, buf + 20, n % 7, n) != i) return 2;
            for (int j = 0; j < 128; ++j) if (buf[j] != ref[j]) return 3;
            for (int j = 0; j < 128; ++j) buf[j] = ref[j] = odd[j];
            for (i = 0; i < n; ++i) ref[start+i] *= ref[20+i];
            scale(buf + start, buf + 20, n);
            for (int j = 0; j < 128; ++j) if (buf[j] != ref[j]) return 9;
        }
    }
    for (int n = 0; n <= 110; ++n) {
        const volatile unsigned *a = x, *b = y, *c = z;
        unsigned seed = n % 2 ? 0x80000001u : x[n];
        unsigned sum = seed, xr = seed, cmp = 0, fold = seed, twice = 0;
        // A long product with many even factors would always wrap to zero.
        const volatile unsigned *unaligned = odd + 1;
        unsigned prod = seed | 1u, mixed = seed, even = seed;
        unsigned ands = seed, ors = seed, low = seed;
        masks(buf, x, y, z, seed, n);
        for (int i = 0; i < n; ++i) {
            unsigned v = a[i], w = b[i];
            unsigned m = ((v + seed) | w) & ((c[i] - 1u) ^ (unsigned)(v == w));
            if (buf[i] != (m & 1)) return 4;
            sum += v << 13;
            xr ^= v + w;
            fold += fold ^ v;
            twice += v << 1;
            prod *= unaligned[i];
            mixed ^= v * w;
            even *= v;
            ands &= v | 0xaaaaaaaau;
            ors |= w & 0x11111111u;
            low &= v == w;
            cmp += (v == seed) + 3*(v != w) + 11*(v < w) + 23*(v <= seed)
                   + 47*(v > seed) + 97*(v >= 0x80000000u);
        }
        if (accumulate(x, n, seed) != sum || parity(x, y, n, seed) != xr) return 5;
        if (compare(x, y, n, seed) != cmp) return 6;
        if (recurrence(x, n, seed) != fold || observed(x, n) != twice) return 7;
        if (product(odd + 1, n, seed | 1u) != prod || product(x, n, seed) != even) return 10;
        if (mixed_product(x, y, n, seed) != mixed) return 11;
        if (bit_folds(x, y, n, seed) != (ands ^ ors ^ low)) return 15;
        filtered(buf, x, y, n);
        for (int i = 0; i < n; ++i) if (buf[i] != (a[i] >= b[i] ? a[i] : 0u)) return 16;
        for (int i = 0; i < n; ++i) buf[i] = x[i];
        if (all_equal(x, buf, n, 0xfacedeadu) != 0xfacedeadu) return 17;
        unsigned any = seed;
        for (int i = 0; i < n; ++i) any |= a[i] & 0x11111111u;
        if (bit_folds(x, buf, n, seed) != (ands ^ any ^ (n ? seed & 1u : seed))) return 18;
        // Exercise a single mismatch in each lane and in the scalar tail.
        for (int i = 0; i < n; ++i) {
            buf[i] ^= 1u;
            if (all_equal(x, buf, n, 0xfacedeadu)) return 19;
            buf[i] ^= 1u;
        }
        even_mask(buf, x, n, seed);
        for (int i = 0; i < n; ++i) if (buf[i] != 0u - seed) return 12;
        odd_mask(buf, x, n);
        for (int i = 0; i < n; ++i) if (buf[i] != (a[i] == 0x80000001u)) return 13;
        other_masks(buf, x, y, n);
        for (int i = 0; i < n; ++i) {
            unsigned v = a[i], w = b[i];
            unsigned want = (v == 0x80000002u ? w & 1u : 2u * (v & 1u)) + 8u * (v < w);
            if (buf[i] != want) return 14;
        }
        nested(buf, x, y, n);
        unsigned matches = 0;
        for (int i = 0; i < n; ++i) {
            unsigned v = a[i], w = b[i];
            unsigned any = v != 0, six = v != 0 && v != 0x80000000u;
            matches += any + 113u * six + 13001u * (v == 1);
            unsigned want = 5u + 2u * (v != w) + (any ? 32u : 8u) + (six ? 0u : 16u);
            if (buf[i] != want) return 20;
        }
        if (nonzero(x, n) != matches) return 21;
        selected_bits(buf, x, n);
        for (int i = 0; i < n; ++i) {
            unsigned v = a[i];
            unsigned want = 0xe0000008u | ((v >> 31) << 8) | ((v != 0) << 7)
                          | ((v == 0) << 5) | ((v < 0xff000000u) << 4)
                          | ((v == 0x80000001u) << 2) | (((v & 0x7fffffffu) == 1) << 1)
                          | (v == 1);
            if (buf[i] != want) return 24;
        }
        size_t first = n % 3, end = n, count = end - first;
        unsigned init = seed | 1u, value = init, twice_prod = init, four_prod = init;
        const volatile unsigned *words = marked;
        for (size_t i = first; i < end; ++i) {
            value += words[i] * init * 31u;
            twice_prod *= words[i] * 2u;
            four_prod *= words[i] * 4u;
        }
        if (reductions(marked, first, end, init, buf) != end) return 25;
        if (buf[0] != value || buf[1] != (end > 37 ? 0 : init) ||
            buf[2] != twice_prod || buf[3] != four_prod ||
            buf[4] != init + (unsigned)count || buf[5] != (init ^ (count & 1))) return 26;
        signed_shift(buf, signed_input, n);
        for (int i = 0; i < n; ++i) if (buf[i] != (unsigned)((i - 63) >> 1)) return 8;
    }
    puts("word vectors passed");
    return 0;
}
