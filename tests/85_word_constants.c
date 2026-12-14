#include <stddef.h>
#include <stdio.h>

typedef unsigned U;
#define KEEP __attribute__((noinline))

KEEP void biased(U *out, const U *x, const U *y, size_t n)
{
    for (size_t i = 0; i < n; ++i)
        out[i] = (U)((x[i] ^ 632971671u) >= y[i]);
}

KEEP void sign(U *out, const U *x, size_t n)
{
    for (size_t i = 0; i < n; ++i)
        out[i] = (U)(0x80000000u < (0x80000000u ^ x[i]));
}

KEEP void offsets(U *out, const U *x, size_t n, U k)
{
    for (size_t i = 0; i < n; ++i)
        out[i] = ((x[i] - k) - k) - ((U)(k == 3572746352u) << 3);
}

KEEP void varying(U *out, const U *x, const U *y, size_t n, U k)
{
    for (size_t i = 0; i < n; ++i)
        out[i] = (x[i] - k) - (y[i] ^ 0x80000000u);
}

KEEP void wrap(U *out, const U *x, const U *y, size_t n, U k)
{
    for (size_t i = 0; i < n; ++i)
        out[i] = ((x[i] | y[i]) + (U)(k > y[i])) == 0;
}

KEEP void diff(U *out, const U *x, const U *y, size_t n)
{
    for (size_t i = 0; i < n; ++i)
        out[i] = (U)((x[i] - y[i]) != 0) + (U)((y[i] ^ x[i]) == 0) * 3;
}

int main(void)
{
    static const U keys[] = {0, 1, 632971671u, 0x7fffffffu, 0x80000000u,
                             0x80000001u, 3572746352u, ~0u};
    U x[128], y[128], z[129];
    for (U i = 0; i < 128; ++i) {
        x[i] = i < 64 ? keys[i / 8] : i * 2654435761u;
        y[i] = i < 64 ? keys[i % 8] : i * 31337;
    }
    for (size_t n = 0; n <= 128; ++n) {
        z[n] = 0xabc;
        biased(z, x, y, n);
        for (size_t i = 0; i < n; ++i)
            if (z[i] != (y[i] <= (632971671u ^ x[i]))) return 1;
        sign(z, x, n);
        for (size_t i = 0; i < n; ++i)
            if (z[i] != (x[i] > 0 && x[i] < 0x80000000u)) return 2;
        U k = keys[n % 8];
        offsets(z, x, n, k);
        for (size_t i = 0; i < n; ++i)
            if (z[i] != x[i] - (2*k + (k == 3572746352u ? 8u : 0u))) return 3;
        varying(z, x, y, n, k);
        for (size_t i = 0; i < n; ++i)
            if (z[i] != x[i] - (k + (y[i] ^ 0x80000000u))) return 4;
        wrap(z, x, y, n, k);
        for (size_t i = 0; i < n; ++i)
            if (z[i] != ((x[i] | y[i]) == (y[i] < k ? ~0u : 0u))) return 5;
        diff(z, x, y, n);
        for (size_t i = 0; i < n; ++i)
            if (z[i] != (x[i] == y[i] ? 3u : 1u)) return 6;
        if (z[n] != 0xabc) return 7;
    }
    puts("ok");
}
