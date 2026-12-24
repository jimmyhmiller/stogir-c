#include <fenv.h>
double fma(double, double, double);

#pragma STDC FENV_ACCESS ON
static volatile double operand = 0x1.0000000000001p0;
static volatile double sink;

static __attribute__((noinline)) void one(int op) {
    double x = operand;
    if (op == 1) sink = 0.0 / 0.0;
    if (op == 2) sink = x * 0x1p1023 * 2;
    if (op == 3) sink = x / 0.0;
}

/* The library's fma, or the machine's: done each time, in the rounding that is then in force. */
static __attribute__((noinline)) int fused(double x, double y, double z) {
    fesetround(FE_UPWARD);
    double up = fma(x, y, z);
    fesetround(FE_DOWNWARD);
    double down = fma(x, y, z);
    fesetround(FE_TONEAREST);
    feclearexcept(FE_ALL_EXCEPT);
    fma(x, y, z);
    return up - down == 0x1p-52 && fetestexcept(FE_INEXACT);
}

int main(void) {
    if (!fused(0.1, 0.3, 1.0)) return 6;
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
