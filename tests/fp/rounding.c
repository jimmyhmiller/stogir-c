#include <fenv.h>

#pragma STDC FENV_ACCESS ON
static volatile double operand = 0x1.0000000000001p0;
static volatile double sink;

static __attribute__((noinline)) void one(int op) {
    double x = operand;
    if (op == 1) sink = 0.0 / 0.0;
    if (op == 2) sink = x * 0x1p1023 * 2;
    if (op == 3) sink = x / 0.0;
}

int main(void) {
    int exceptions[] = { 0, FE_INVALID, FE_OVERFLOW | FE_INEXACT, FE_DIVBYZERO };
    for (int i = 0; i != 4; ++i) {
        feclearexcept(FE_ALL_EXCEPT);
        one(i);
        if (fetestexcept(FE_ALL_EXCEPT) != exceptions[i]) return 1 + i;
    }
    fesetround(FE_DOWNWARD);
    double a = 1.0 + 0x1p-53;
    fesetround(FE_UPWARD);
    double b = 1.0 + 0x1p-53;
    return (a == 1.0 && b == 0x1.0000000000001p0) ? 0 : 5;
}
