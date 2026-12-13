#include <stdio.h>
#include <stdint.h>
#include <limits.h>

/* The mathematical result is compared with the destination type even
   when neither operand has that type. Check the stored low bits too. */
#define CHECK(op, a, b, type) do {                                          \
    type out;                                                               \
    int overflow = __builtin_##op##_overflow(a, b, &out);                    \
    printf("%d/%llx ", overflow, (unsigned long long)out);                  \
} while (0)

static void __attribute__((noinline)) probe(int64_t s, uint64_t u)
{
    CHECK(add, s, u, int64_t);
    CHECK(add, u, (signed char)s, unsigned short);
    CHECK(add, (unsigned)u, (unsigned)s, int64_t);
    CHECK(sub, s, u, uint64_t);
    CHECK(sub, u, s, signed char);
    CHECK(sub, (uint16_t)u, (uint16_t)s, int);
    CHECK(mul, u, s, int64_t);
    CHECK(mul, u, u, uint64_t);
    CHECK(mul, s, s, uint64_t);
    CHECK(mul, (unsigned)u, (signed char)s, int);
    CHECK(mul, (short)s, (short)u, unsigned char);
    putchar('\n');
}

int main(void)
{
#if !__has_builtin(__builtin_usubll_overflow) || !__has_builtin(__builtin_smul_overflow)
#error "missing typed overflow family"
#endif
    CHECK(uaddll, UINT64_MAX, 1, unsigned long long);
    CHECK(usubll, 0, 1, unsigned long long);
    CHECK(smull, LONG_MIN, -1, long);
    CHECK(sadd, 0x100000001LL, INT_MAX, int);
    CHECK(usub, -1LL, UINT_MAX, unsigned int);
    CHECK(umul, 0x100000000ULL, UINT_MAX, unsigned int);
    puts("");
    probe(-1, UINT64_MAX);
    probe(INT64_MIN, 2);
    probe(INT64_MIN, (uint64_t)INT64_MAX + 1);
    probe(INT64_MAX, 1);
    probe(-129, 127);
    probe(-1, 0);
    probe(127, 0xffffffff);
    probe(65536, 65536);
    int a = 126, b = 2, i = 0;
    signed char dst[2] = {0, 0};
    int ov = __builtin_add_overflow(a++, b++, &dst[i++]);
    printf("%d %d %d %d %d\n", ov, a, b, i, dst[0]);
}
