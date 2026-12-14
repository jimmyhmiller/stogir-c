#include <stddef.h>
#include <stdio.h>

typedef unsigned U;
#define KEEP __attribute__((noinline))

KEEP U squares(const U *x, const U *y, size_t n, U acc)
{
    for (size_t i = 0; i < n; ++i)
        acc ^= (y[i] * y[i]) & (U)(y[i] == x[i]);
    return acc;
}

KEEP U products(const U *x, const U *y, size_t n, U acc)
{
    for (size_t i = 0; i < n; ++i)
        acc += x[i] * x[i] - y[i] * x[i];
    return acc;
}

KEEP void high(U *dst, const U *x, size_t n, U k)
{
    for (size_t i = 0; i < n; ++i)
        dst[i] = ((U)(x[i] == 2021354191u) - (k << 11)) >> 30;
}

KEEP void borrow(U *dst, const U *x, size_t n, U k)
{
    for (size_t i = 0; i < n; ++i)
        dst[i] = ((k << 11) - (U)(x[i] == 2021354191u)) >> 30;
}

KEEP void compare(U *dst, const U *x, const U *y, size_t n)
{
    for (size_t i = 0; i < n; ++i)
        dst[i] = (U)(x[i] < y[i]) < ((y[i] & 15u) << 21);
}

KEEP U odd(const U *x, const U *y, size_t n, U k)
{
    for (size_t i = 0; i < n; ++i)
        k += (U)(x[i] < y[i]) & ((U)(y[i] > 7) - 7u);
    return k;
}

KEEP void copy_shift(U *dst, const U *src, unsigned n, U k)
{
    for (unsigned i = 0; i < n; ++i)
        dst[i] = 0u - (k - src[i]);
}

int main(void)
{
    static const U keys[] = {0, 1, 7, 8, 2021354191u, 0x80000000u, ~1u, ~0u};
    U x[129], y[129], dst[161], ref[161];
    for (U i = 0; i < 129; ++i) {
        x[i] = i < 64 ? keys[i >> 3] : i * 2654435761u;
        y[i] = i < 64 ? keys[i & 7] : i * 31337u;
    }
    for (U n = 0; n <= 129; ++n) {
        U k = keys[n & 7], a = k, b = k, c = k;
        for (U i = 0; i < n; ++i) {
            if (x[i] == y[i]) a ^= x[i] & 1;
            b += (x[i] - y[i]) * x[i];
            if (x[i] < y[i] && y[i] <= 7) ++c;
        }
        if (squares(x, y, n, k) != a || products(x, y, n, k) != b) return 1;
        if (odd(x, y, n, k) != c) return 2;
        dst[n] = 17;
        high(dst, x, n, k);
        for (U i = 0; i < n; ++i)
            if (dst[i] != ((0u - (k << 11)) >> 30)) return 3;
        borrow(dst, x, n, k);
        for (U i = 0; i < n; ++i) {
            U value = k << 11;
            if (x[i] == 2021354191u) --value;
            if (dst[i] != value >> 30) return 4;
        }
        compare(dst, x, y, n);
        for (U i = 0; i < n; ++i)
            if (dst[i] != ((y[i] & 15) != 0)) return 5;
        if (dst[n] != 17) return 6;
        for (U off = 0; off <= 17; ++off) {
            for (U i = 0; i < 161; ++i) dst[i] = ref[i] = k + i;
            for (U i = 0; i < n; ++i) ref[i + off] = ref[i] - k;
            copy_shift(dst + off, dst, n, k);
            for (U i = 0; i < 161; ++i)
                if (dst[i] != ref[i]) return 7;
        }
    }
    puts("ok");
}
