// Integer exponents have a different calling convention from pow(x, y).
#include <limits.h>

#if !__has_builtin(__builtin_powif) || !__has_builtin(__builtin_powi) || !__has_builtin(__builtin_powil)
#error integer power builtins are missing
#endif

static const float small = __builtin_powif(2.0f, -8);
static const double even = __builtin_powi(-1.0, INT_MIN);
static const long double wide = __builtin_powil(2.0L, 50);

__attribute__((noinline)) static float power(float x, int n) { return __builtin_powif(x, n); }
__attribute__((noinline)) static double inverse(double x) { return __builtin_powi(x, -5); }
__attribute__((noinline)) static long double cube(long double x) { return __builtin_powil(x, 3); }

int main(void)
{
    volatile int n = -3;
    volatile double x = 2.0;
    if (small != 0x1p-8f || even != 1.0 || wide != 0x1p50L) return 1;
    if (power(-2, n) != -0.125f || inverse(x) != 0x1p-5 || cube(x) != 8) return 2;
    if (__builtin_powi(x++, 0) != 1.0 || x != 3.0) return 3;
    if (__builtin_powil(x++, 5) != 243 || x != 4.0) return 4;
    if (__builtin_powi(-x, n++) != -0x1p-6 || n != -2) return 5;
    if (__builtin_powil(-x, n) != 0x1p-4L) return 6;
    if (!__builtin_signbit(__builtin_powi(-0.0, 3))) return 7;
    if (__builtin_signbit(__builtin_powif(-0.0f, 2))) return 8;
    return 0;
}
