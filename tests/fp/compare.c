#include <fenv.h>

#pragma STDC FENV_ACCESS ON

/* Read the flag separately from checking the comparison result. Sharing
   a comparison across feclearexcept would also get these tests wrong. */
#define CHECK(test, expected, invalid) do {                   \
    feclearexcept(FE_ALL_EXCEPT);                             \
    volatile int r = (test);                                  \
    if (r != (expected)) return __LINE__;                     \
    if (!!fetestexcept(FE_INVALID) != (invalid)) return __LINE__; \
} while (0)

#define COMPARE(type, quiet_nan) do {                         \
    volatile type x = (quiet_nan), y = 1;                     \
    CHECK(x > y, 0, 1);                                       \
    CHECK(y <= x, 0, 1);                                      \
    CHECK(x < y, 0, 1);                                       \
    CHECK(y >= x, 0, 1);                                      \
    CHECK(x == y, 0, 0);                                      \
    CHECK(x != y, 1, 0);                                      \
    CHECK(__builtin_isless(x, y), 0, 0);                      \
    CHECK(__builtin_islessequal(x, y), 0, 0);                 \
    CHECK(__builtin_isgreater(x, y), 0, 0);                   \
    CHECK(__builtin_isgreaterequal(x, y), 0, 0);              \
    CHECK(__builtin_islessgreater(x, y), 0, 0);               \
    CHECK(__builtin_isunordered(x, y), 1, 0);                 \
    x = -2;                                                   \
    CHECK(__builtin_isless(x, y), 1, 0);                      \
    CHECK(__builtin_islessequal(x, x), 1, 0);                 \
    CHECK(__builtin_isgreater(y, x), 1, 0);                   \
    CHECK(__builtin_isgreaterequal(y, y), 1, 0);              \
    CHECK(__builtin_isgreater(x, y), 0, 0);                   \
    CHECK(__builtin_islessequal(y, x), 0, 0);                 \
} while (0)

_Static_assert(__builtin_isless(-1, 2.0f), "less");
_Static_assert(__builtin_isgreaterequal(0.0, -0.0), "signed zero");
_Static_assert(!__builtin_isless(__builtin_nan(""), 1.0), "unordered");

int main(void) {
    COMPARE(float, __builtin_nanf(""));
    COMPARE(double, __builtin_nan(""));
    COMPARE(long double, __builtin_nanl(""));
    return 0;
}
