#include <stddef.h>
#include <stdio.h>

typedef unsigned U;
#define KEEP __attribute__((noinline))

KEEP void shift(U *restrict out, const U *x, const U *y, size_t n)
{
    for (size_t i = 0; i < n; ++i)
        out[i] = ((U)(x[i] < y[i]) << 9) | ((U)(x[i] >= y[i]) << 31);
}

KEEP void two(U *out, const U x[restrict], const U *y, size_t n)
{
    for (size_t i = 0; i < n; ++i)
        out[i] = ((U)(x[i] != y[i]) & (U)(x[i] <= 7)) << 5;
}

/* Only x is independent of out. A write may feed the next y load. */
KEEP void mixed(U *out, const U *restrict x, const U *y, size_t n)
{
    for (size_t i = 0; i < n; ++i)
        out[i] = (x[i] ^ y[i]) + 1;
}

/* After the assignment both streams are based on out. */
KEEP void reassigned(U *restrict out, const U *x, size_t n)
{
    if (n > 1) x = out - 1;
    for (size_t i = 0; i < n; ++i)
        out[i] = x[i] + 3;
}

KEEP void source(const U **src, const U *value)
{
    *src = value;
}

KEEP void indirect(U *restrict out, const U *x, size_t n)
{
    source(&x, out - 1);
    for (size_t i = 0; i < n; ++i)
        out[i] = x[i] + 7;
}

int main(void)
{
    U x[130], y[130], z[132];
    for (U i = 0; i < 130; ++i) {
        x[i] = i % 3 == 0 ? i & 15u : i * 2654435761u;
        y[i] = i % 5 == 0 ? x[i] : (i * 17u) ^ (i << 24);
    }
    for (size_t n = 0; n <= 130; ++n) {
        z[0] = 41;
        z[n + 1] = 53;
        shift(z + 1, x, y, n);
        for (size_t i = 0; i < n; ++i)
            if (z[i + 1] != (x[i] < y[i] ? 512u : 0x80000000u)) return 1;
        two(z + 1, x, y, n);
        for (size_t i = 0; i < n; ++i)
            if (z[i + 1] != (x[i] != y[i] && x[i] < 8 ? 32u : 0u)) return 2;
        mixed(z + 1, x, z, n);
        U acc = 41;
        for (size_t i = 0; i < n; ++i) {
            acc = (acc ^ x[i]) + 1;
            if (z[i + 1] != acc) return 3;
        }
        reassigned(z + 1, x, n);
        for (size_t i = 1; i <= n; ++i)
            if (z[i] != (n > 1 ? 41 + (U)i * 3 : x[0] + 3)) return 4;
        indirect(z + 1, x, n);
        for (size_t i = 1; i <= n; ++i)
            if (z[i] != 41 + (U)i * 7) return 5;
        if (z[0] != 41 || z[n + 1] != 53) return 6;
    }
    puts("ok");
}
