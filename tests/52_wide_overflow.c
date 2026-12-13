#include <stdio.h>
#include <stdint.h>

#ifdef __SIZEOF_INT128__
typedef __int128 i128;
typedef unsigned __int128 u128;
#define HIGH ((u128)1 << 127)
#define NUMBER ((u128)0x1020304050607080ULL << 64 | 0x90a0b0c0d0e0f000ULL)
_Static_assert(NUMBER >> 68 == 0x102030405060708ULL, "wide logical shift");
_Static_assert(((i128)HIGH >> 99) == -268435456, "wide signed shift");
_Static_assert((u128)-1 == (HIGH | (HIGH - 1)), "wide extension");
_Static_assert(HIGH && !!HIGH && (_Bool)HIGH, "high half in condition");
_Static_assert(HIGH / 13 * 13 + HIGH % 13 == HIGH, "wide divmod");
_Static_assert((u128)0x1p92 == (u128)1 << 92, "float to wide");
_Static_assert((double)HIGH == 0x1p127, "wide to double");
_Static_assert((i128)HIGH < (i128)NUMBER && HIGH > NUMBER, "wide comparison");
static volatile u128 constants[] = {HIGH, NUMBER, NUMBER * NUMBER, NUMBER / 13, (u128)-1};


static uint64_t digest;

static void observe(int overflow, u128 bits)
{
    digest = digest * 101 + (uint64_t)bits;
    digest = digest * 101 + (uint64_t)(bits >> 64);
    digest = digest * 101 + overflow;
}

#define CHECK(op, a, b, T) do {                            \
    T out;                                                 \
    int overflow = __builtin_##op##_overflow(a, b, &out);  \
    observe(overflow, out);                                \
} while (0)

static void __attribute__((noinline)) arithmetic(u128 a, u128 b)
{
    CHECK(add, a, b, u128);
    CHECK(add, (i128)a, b, i128);
    CHECK(add, (i128)a, (i128)b, i128);
    CHECK(sub, a, b, i128);
    CHECK(sub, a, (i128)b, u128);
    CHECK(sub, (i128)a, b, signed char);
    CHECK(mul, a, b, u128);
    CHECK(mul, (i128)a, b, i128);
    CHECK(mul, (i128)a, (i128)b, i128);
    CHECK(mul, a, (int64_t)b, uint64_t);
    CHECK(mul, (i128)a, (i128)b, int);
    CHECK(mul, (unsigned char)a, -16, u128);
    CHECK(mul, (int64_t)a, (uint64_t)b, i128);
}
#endif

int main(void)
{
#ifdef __SIZEOF_INT128__
    if (constants[0] != HIGH || constants[1] != NUMBER || constants[2] != NUMBER * NUMBER ||
        constants[3] != NUMBER / 13 || constants[4] != (u128)-1) return 1;
    u128 mid = (u128)1 << 64, top = (u128)1 << 127;
    u128 values[] = {0, 1, 2, 4, 15, 127, 128, mid - 1, mid, mid + 1,
                     mid * 3 + 7, top - 1, top, top + 1, -128, -2, -1};
    for (unsigned i = 0; i < sizeof(values) / sizeof(*values); ++i)
        for (unsigned j = 0; j < sizeof(values) / sizeof(*values); ++j)
            arithmetic(values[i], values[j]);
    printf("%llx\n", (unsigned long long)digest);
#endif
    return 0;
}
