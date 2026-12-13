#include <limits.h>

_Static_assert(__builtin_add_overflow_p(ULLONG_MAX, 1, 0ull), "64-bit carry");
_Static_assert(!__builtin_add_overflow_p(ULLONG_MAX, LLONG_MIN, 0ll), "mixed signs");
_Static_assert(__builtin_sub_overflow_p(0, 1u, 0ull), "negative unsigned");
_Static_assert(!__builtin_sub_overflow_p(0, 1u, 0), "negative signed");
_Static_assert(__builtin_mul_overflow_p(LLONG_MIN, -1, 0ll), "64-bit sign");
_Static_assert(!__builtin_mul_overflow_p(LLONG_MIN, 1, 0ll), "signed limit");
_Static_assert(__builtin_mul_overflow_p(ULLONG_MAX, 2, 0ull), "64-bit product");
_Static_assert(!__builtin_mul_overflow_p(0, -1, 0u), "negative zero");
_Static_assert(__builtin_add_overflow_p(120, 8, (signed char)0), "narrow");
_Static_assert(!__builtin_add_overflow_p(-120, -8, (signed char)0), "narrow minimum");

struct bits { unsigned u : 5; signed s : 5; };
static int calls;
static unsigned char called(void) { ++calls; return 0; }
static volatile int n = 15;

#if defined(__SIZEOF_INT128__)
#define WIDE(a, b) (((__uint128_t)(a) << 64) | (b))
#define INPUT WIDE(0x0011223344556677ULL, 0x8899aabbccddeeffULL)
#define REVERSED WIDE(0xffeeddccbbaa9988ULL, 0x7766554433221100ULL)
_Static_assert(__builtin_bswap128(INPUT) == REVERSED, "all 16 bytes");
static volatile __uint128_t wide = INPUT;
#endif

int main(void)
{
#if defined(__SIZEOF_INT128__)
    __uint128_t value = wide;
    if (__builtin_bswap128(value++) != REVERSED || value != INPUT + 1) return 9;
    if (__builtin_bswap128((__uint128_t)-1) != (__uint128_t)-1) return 10;
#endif
    struct bits b = {3, -2};
    if (!__builtin_mul_overflow_p(n, 18, called()) || calls != 1) return 1;
    if (__builtin_add_overflow_p(n, 16, b.u)) return 2;
    if (!__builtin_add_overflow_p(n, 17, b.u)) return 3;
    if (!__builtin_add_overflow_p(n, 1, b.s)) return 4;
    if (__builtin_sub_overflow_p(n, 31, b.s)) return 5;
    if (!__builtin_sub_overflow_p(n, 32, b.s)) return 6;
    if (b.u != 3 || b.s != -2) return 7;
    int i = 0;
    if (__builtin_mul_overflow_p(n, 2, i++) || i != 1) return 8;
    return 0;
}
