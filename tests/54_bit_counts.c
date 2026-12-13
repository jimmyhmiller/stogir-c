#include <limits.h>
#include <stdio.h>

_Static_assert(__builtin_parity(3) == 0, "even");
_Static_assert(__builtin_parityll(1ULL << 63) == 1, "odd");
_Static_assert(__builtin_clrsb(-1) == 31, "sign fill");
_Static_assert(__builtin_clrsbll(1LL << 62) == 0, "top data bit");

static __attribute__((noinline)) void counts(long long x)
{
    printf("%d %d %d %d %d %d\n", __builtin_clrsb(x),
           __builtin_clrsbl(x), __builtin_clrsbll(x), __builtin_parity(x),
           __builtin_parityl(x), __builtin_parityll(x));
}

int main(void)
{
    counts(0);
    counts(-1);
    counts(INT_MIN);
    counts(LLONG_MIN);
    counts(LLONG_MAX);
    for (int i = 0; i < 63; ++i) {
        counts(1LL << i);
        counts(~(1LL << i));
    }
    return 0;
}
