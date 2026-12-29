// The test driver adds one step at a time in the active rounding mode.
// Compare all stored bits and exception flags, including inexact changes
// to a counter and overflow close to the end of the loop.
#ifndef DRIVER
#define COUNTER(name, T, I, start, step, count) \
void name(T *restrict d, const T *restrict a) { \
    T x = start; \
    for (I i = 0; i < count; ++i) { \
        x += step; \
        d[i] = x * a[i]; \
    } \
}
#else
#include <fenv.h>
#include <stdio.h>
#include <string.h>
#pragma STDC FENV_ACCESS ON
#define COUNTER(name, T, I, start, step, count) \
void name(T *, const T *); \
static int check_##name(void) { \
    T a[count], expected[count], got[count]; \
    for (I i = 0; i < count; ++i) a[i] = (i & 1) ? -1 : 1; \
    volatile T x = start; \
    feclearexcept(FE_ALL_EXCEPT); \
    for (I i = 0; i < count; ++i) { \
        x += step; \
        expected[i] = x * a[i]; \
    } \
    int flags = fetestexcept(FE_ALL_EXCEPT); \
    feclearexcept(FE_ALL_EXCEPT); \
    name(got, a); \
    int actual = fetestexcept(FE_ALL_EXCEPT); \
    if (flags != actual || memcmp(expected, got, sizeof got)) { \
        fprintf(stderr, "%s rounding %d flags %x vs %x\n", #name, fegetround(), flags, actual); \
        return 1; \
    } \
    return 0; \
}
#endif

COUNTER(two_f, float, int, 0, 2.0f, 257)
COUNTER(two_d, double, unsigned long, 0, 2.0, 257)
COUNTER(exact_f, float, unsigned long, 0, -0x1.8p-5f, 256)
COUNTER(exact_d, double, int, 0, -0x1.8p-5, 256)
COUNTER(round_f, float, int, 0, 0x1.000002p0f, 257)
COUNTER(round_d, double, unsigned long, 0, 0x1.0000000000001p0, 257)
COUNTER(limit_f, float, unsigned, 0, 0x1.0001p0f, 257)
COUNTER(limit_d, double, int, 0, 0x1.000000000001p0, 257)
COUNTER(overflow_f, float, int, 0, 0x1p119f, 512)
COUNTER(overflow_d, double, int, 0, 0x1p1015, 512)
COUNTER(tiny_f, float, int, 0, 0x1p-149f, 257)
COUNTER(tiny_d, double, int, 0, 0x1p-1074, 257)
COUNTER(offset_f, float, int, 0x1p24f, 1.0f, 257)
COUNTER(offset_d, double, int, 0x1p53, 1.0, 257)

#ifdef DRIVER
int main(void) {
    int modes[] = {FE_TONEAREST, FE_UPWARD, FE_DOWNWARD, FE_TOWARDZERO};
    int failed = 0;
    for (unsigned i = 0; i < sizeof modes / sizeof modes[0]; ++i) {
        if (fesetround(modes[i])) return 2;
        failed |= check_two_f() | check_two_d() | check_exact_f() | check_exact_d();
        failed |= check_round_f() | check_round_d() | check_limit_f() | check_limit_d();
        failed |= check_overflow_f() | check_overflow_d() | check_tiny_f() | check_tiny_d();
        failed |= check_offset_f() | check_offset_d();
    }
    return failed;
}
#endif
