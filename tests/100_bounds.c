extern int printf(const char *, ...);
#include <stdint.h>

#define KEEP static __attribute__((noinline))

/* The same exits can be reached by different combinations of true
   and false branches. The accepted interval can cross zero. */
KEEP int indexed(const int *base, int i)
{
    if (i < 0 || i >= 9) return -3;
    return i[base];
}

KEEP int centered(const int *base, int64_t i)
{
    if (i <= -4 || 5 < i) return -5;
    return base[i + 3];
}

KEEP int reversed(const int *base, unsigned i)
{
    if (i > 23u && i <= 32u) return base[i - 24];
    return -9;
}

KEEP int upper(const int *base, uint64_t i)
{
    if (UINT64_MAX - 4 < i || i < UINT64_MAX - 12) return -15;
    return base[i - (UINT64_MAX - 12)];
}

KEEP int extremes(const int *base, int64_t i)
{
    if (i >= INT64_MIN + 9 || i < INT64_MIN + 1) return -21;
    return base[i - (INT64_MIN + 1)];
}

KEEP unsigned retry(unsigned a, unsigned b, unsigned n, const unsigned *p)
{
    if (a < b && --n != 0) return *p ^ n;
    return a | 64;
}

KEEP unsigned either(int a, int b, uint64_t n, const unsigned *p)
{
    if (a <= b || n == 7) return n >> 3;
    return *p + (unsigned)b;
}

KEEP unsigned guarded(unsigned a, unsigned b, const unsigned *p)
{
    if (a != b && *p != 0 && 100u / *p != 0) return a;
    return b;
}

int main(void)
{
    int base[] = {3, 5, 7, 11, 17, 19, 23, 29, 37};
    unsigned x = 0, y = 0;
    for (int i = -48; i <= 48; ++i) {
        uint64_t u = (uint64_t)i;
        x = 257u * x + indexed(base, i);
        x = 257u * x + centered(base, i);
        x = 257u * x + reversed(base, (unsigned)i);
        x = 257u * x + upper(base, u);
        x = 257u * x + extremes(base, i < 0 ? INT64_MAX + i : INT64_MIN + i);
        x += indexed(base, i < 0 ? INT32_MAX + i : INT32_MIN + i);
        for (int j = -9; j <= 9; ++j) {
            unsigned k = j * (unsigned)i;
            y = y * 31 + retry((unsigned)i, (unsigned)j, k, &x);
            y = y * 31 + either(i, j, u, &x);
            y = y * 31 + guarded(i, j, i == j ? (const unsigned *)0 : &k);
        }
    }
    printf("%u %u\n", x, y);
}
