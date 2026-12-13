#include <stdio.h>
#include <stdlib.h>

_Static_assert(__builtin_abs(-17) == 17, "abs");
_Static_assert(__builtin_llabs(-0x100000001LL) == 0x100000001LL, "llabs");
_Static_assert(_Generic(__builtin_strspn("a","a"), size_t: 1, default: 0), "size_t");
_Static_assert(_Generic(__builtin_ceilf(1), float: 1, default: 0), "float");
_Static_assert(_Generic(__builtin_ceill(1), long double: 1, default: 0), "long double");

static volatile double x = -2.25;
static volatile long long big = -0x300000004LL;
static int calls;

static int arg(void) {
    ++calls;
    return -9;
}

int main(void) {
    int i = __builtin_abs(arg());
    printf("%d %d %ld %lld %lld\n", i, calls, __builtin_labs(-(long)i),
           __builtin_llabs(big), llabs(big + 4));
    printf("%g %g %g %g %g %g\n",
           __builtin_ceilf(x), (double)__builtin_ceill(x), (double)__builtin_floorl(x),
           __builtin_pow(-x, 2), __builtin_fma(x, 4, 9), __builtin_fmod(x, 2));
    const char *s = "abcdeab";
    printf("%zu %zu %s\n", __builtin_strspn(s, "cab"), __builtin_strcspn(s, "de"),
           __builtin_strpbrk(s, "de"));
    return 0;
}
