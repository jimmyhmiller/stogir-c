#include <fenv.h>
extern double fabs(double);
extern void impossible(void);
#ifndef __OPTIMIZE__
void impossible(void) { __builtin_abort(); }
#endif

__attribute__((noinline)) void compare(double input) {
    double magnitude = fabs(input);
    double zero = 0.0;
    if (magnitude < zero) impossible();
}

int main(void) {
    volatile double x = __builtin_nan("");
    feclearexcept(FE_ALL_EXCEPT);
    compare(1.0);
    if (fetestexcept(FE_INVALID)) return 1;
    compare(x);
    if (!fetestexcept(FE_INVALID)) return 2;
    return 0;
}
