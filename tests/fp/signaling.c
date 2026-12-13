#include <fenv.h>
extern double fabs(double);
union F { float f; unsigned u; };
union D { double d; unsigned long long u; };

int main(void) {
    volatile union F negative = { .u = 0xff800137u };
    volatile union D wide = { .u = 0xfff0000000000231ull };
    union F absolute;
    union D magnitude;

    feclearexcept(FE_ALL_EXCEPT);
    absolute.f = __builtin_fabsf(negative.f);
    if (absolute.u != 0x7f800137u || fetestexcept(FE_INVALID)) return 1;
    magnitude.d = __builtin_fabs(wide.d);
    if (magnitude.u != 0x7ff0000000000231ull || fetestexcept(FE_INVALID)) return 2;
#ifdef __OPTIMIZE__
    absolute.f = fabs(negative.f);
    if (absolute.u != 0x7f800137u || fetestexcept(FE_INVALID)) return 3;
#endif
    volatile float nan = __builtin_nanf("");
    volatile int result = nan > __builtin_inf();
    if (result || !fetestexcept(FE_INVALID)) return 4;
    feclearexcept(FE_ALL_EXCEPT);
    result = __builtin_isless(nan, -__builtin_inf());
    if (result || fetestexcept(FE_INVALID)) return 5;
    return 0;
}
