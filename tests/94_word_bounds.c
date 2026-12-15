#include <stdint.h>
#include <stdio.h>

#define KEEP static __attribute__((noinline))

/* Branches on either side of the add-immediate range. Negative words
   and their unsigned bit patterns need the same carry and zero flags. */
KEEP unsigned tags(uint32_t u, int32_t i, uint64_t v, int64_t j)
{
    unsigned s = 0;
    if (u >= 0xfffffff7u) s += u;
    if (u < 0xfffff001u) s ^= 1;
    if (u <= 0xfffff000u) s += 3;
    if (i < -9) s += (unsigned)i * 7;
    if (-4095 <= i) s *= 11;
    if (i == -1) s ^= 65537;
    if (v >= UINT64_MAX - 8) s += 19;
    if (v < UINT64_MAX - 4095) s ^= 23;
    if (j <= -4095) s *= 29;
    if (-1 < j) s ^= 31;
    if (j != -9) s += 37;
    return s;
}

KEEP uint64_t extend(uint32_t a, int32_t b)
{
    int64_t s = b;
    uint64_t u = a;
    uint64_t r = (u < 0xfffffff7ULL) + (s <= -9) * 2;
    r += (s < -2147483649LL) * 4 + (s >= 2147483648LL) * 8;
    r += (u < 4294967296ULL) * 16 + (u > 0x80000000ULL) * 32;
    r += ((uint64_t)s > 0x80000000ULL) * 64;
    return r + a * (uint64_t)a + (uint64_t)(s * 24);
}

/* Accesses below the base, including the boundary of a signed
   nine-bit displacement. Sign extension must still use the load width. */
KEEP int64_t offsets(int32_t *p, int16_t *q, signed char *c, double *d)
{
    p[-64] += 11;
    q[-4] = q[-1];
    c[-1] = c[-256];
    d[-3] = d[-4] * 3.0;
    return (int64_t)p[-65] + p[-64] + q[-4] + c[-1] + (int64_t)d[-3];
}

/* Load and extension can share a machine instruction. A narrowed
   switch must read the actual loaded value even in that case. */
KEEP uint32_t signed_case(const int32_t *p, uint32_t x)
{
    switch (*p) {
    case -1: return x * 3;
    case 0: return x + 13;
    case 1: return x ^ 0x55;
    default: return x - 9;
    }
}

KEEP uint32_t unsigned_case(const uint32_t *p, uint32_t x)
{
    switch (*p) {
    case 0xfffffff6: return x * 3;
    case 0xffffefff: return x << 2;
    case 0x80000000: return x - 37;
    case 1: return x ^ 0x55;
    default: return x + 9;
    }
}

KEEP uint32_t wide_case(uint64_t v, uint32_t x)
{
    switch (v) {
    case 0x100000000ULL: return x * 3;
    case 0x8000000000000000ULL: return x ^ 7;
    case (uint64_t)-9: return x << 3;
    case 0xfffffff7: return x - 13;
    default: return x + 1;
    }
}

int main(void)
{
    uint64_t values[] = {
        0, 1, 4095, 4096, 0x7fffffff, 0x80000000, 0xffffefff, 0xfffff000,
        0xfffff001, 0xfffff002, 0xfffffff6, 0xfffffff7, 0xfffffff8,
        0xffffffff, 0x100000000ULL, -4097, -4096, -4095, -4094, -10, -9, -8, -1,
        0x7fffffffffffffffULL, 0x8000000000000000ULL
    };
    uint64_t hash = 0;
    for (unsigned i = 0; i < sizeof values / sizeof *values; i++) {
        uint64_t x = values[i];
        hash = hash * 29 + tags(x, (int32_t)x, x, (int64_t)x);
        hash += extend(x, (int32_t)x);
        int32_t s = (int32_t)x;
        uint32_t u = (uint32_t)x;
        hash += signed_case(&s, i) + unsigned_case(&u, i) + wide_case(x, i);
    }
    int32_t a[66] = {-123, -0x7fffffff};
    int16_t b[6] = {0, 0, 0, 0, -3210};
    signed char c[257] = {-128};
    double d[5] = {-14.0};
    printf("%llu %lld\n", (unsigned long long)hash,
           (long long)offsets(a + 65, b + 5, c + 256, d + 4));
    printf("%d %d %d %.0f\n", a[1], b[1], c[255], d[1]);
}
