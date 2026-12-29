// Exercise quiet and signaling operands without passing them through
// library calls or scalar conversions that may change the quiet bit.
typedef unsigned long N;

#ifndef DRIVER
#define EXTREME(name, type, op) \
void name(type *restrict dst, const type *x, const type *y, N n) { \
    for (N i = 0; i < n; ++i) dst[i] = op(x[i], y[i]); \
}
EXTREME(least32, float, __builtin_fminf)
EXTREME(most32, float, __builtin_fmaxf)
EXTREME(least64, double, __builtin_fmin)
EXTREME(most64, double, __builtin_fmax)
#else
#include <stdint.h>
#include <stdio.h>
#include <string.h>
void least32(float *, const float *, const float *, N);
void most32(float *, const float *, const float *, N);
void least64(double *, const double *, const double *, N);
void most64(double *, const double *, const double *, N);

// Compare ordered numbers by magnitude and sign. This also orders -0
// below +0. A single quiet NaN gives the number. A signaling NaN or
// two NaNs give a quiet input payload or the canonical quiet NaN.
static int valid(uint64_t x, uint64_t y, uint64_t got, uint64_t sign,
                 uint64_t inf, uint64_t quiet, int high) {
    uint64_t a = x & ~sign, b = y & ~sign;
    if ((a > inf && !(a & quiet)) || (b > inf && !(b & quiet)) || (a > inf && b > inf))
        return (got & ~sign) == (inf | quiet) ||
               (a > inf && got == (x | quiet)) || (b > inf && got == (y | quiet));
    if (a > inf) return got == y;
    if (b > inf) return got == x;
    int less = ((x ^ y) & sign) ? !!(x & sign) : (x & sign) ? a > b : a < b;
    return got == (less != high ? x : y);
}

static int check(int single, int high) {
    uint64_t sign = 1ull << (single ? 31 : 63);
    uint64_t quiet = 1ull << (single ? 22 : 51);
    uint64_t inf = sign - 2 * quiet;
    uint64_t two = sign >> 1, one = two - 2 * quiet;
    uint64_t values[] = {0, 1, 2 * quiet - 1, 2 * quiet, one, one + 1,
                         inf - quiet, inf - quiet + 1, inf - 1, inf,
                         inf + 1, inf + quiet - 1, inf + quiet, inf + quiet + 1, sign - 1};
    const int total = 2 * sizeof values / sizeof *values;
    float a[128], b[128], c[128];
    double d[128], e[128], f[128];
    N size = single ? 4 : 8;
    void *left = single ? (void *)a : (void *)d;
    void *right = single ? (void *)b : (void *)e;
    void *dest = single ? (void *)c : (void *)f;
    // Move an isolated pair through all vector positions and the tail.
    for (int i = 0; i < total; ++i) for (int j = 0; j < total; ++j) {
        uint64_t x = values[i/2] | ((i & 1) ? sign : 0);
        uint64_t y = values[j/2] | ((j & 1) ? sign : 0);
        for (N k = 0; k < 128; ++k) {
            memcpy((char *)left + k*size, &one, size);
            memcpy((char *)right + k*size, &two, size);
        }
        for (N pos = 0; pos < 64; ++pos) {
            N n = pos < 32 ? 96 + pos : 64 + pos;
            N lane = pos < 32 ? pos : n - 1;
            memcpy((char *)left + lane*size, &x, size);
            memcpy((char *)right + lane*size, &y, size);
            if (single) (high ? most32 : least32)(c, a, b, n);
            else (high ? most64 : least64)(f, d, e, n);
            for (N k = 0; k < n; ++k) {
                uint64_t got = 0;
                memcpy(&got, (char *)dest + k*size, size);
                if (k != lane ? got != (high ? two : one) : !valid(x, y, got, sign, inf, quiet, high)) {
                    fprintf(stderr, "%s%lu(%llx, %llx) at %lu/%lu, lane %lu got %llx\n",
                            high ? "max" : "min", 8*size, (unsigned long long)x, (unsigned long long)y,
                            lane, n, k, (unsigned long long)got);
                    return 1;
                }
            }
            memcpy((char *)left + lane*size, &one, size);
            memcpy((char *)right + lane*size, &two, size);
        }
    }
    return 0;
}
int main(void) {
    return check(1, 0) || check(1, 1) || check(0, 0) || check(0, 1);
}
#endif
