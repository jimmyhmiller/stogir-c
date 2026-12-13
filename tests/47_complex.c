#include <stdio.h>
#include <stdarg.h>
#include <complex.h>

#define DEFINE(name, type) \
    typedef type _Complex name; \
    __attribute__((noinline)) static name name##_va(int count, ...) { \
        va_list args; \
        va_start(args, count); \
        name z = va_arg(args, name); \
        va_end(args); \
        return z; \
    } \
    __attribute__((noinline)) static name name##_mul(name a, name b) { return a * b; } \
    __attribute__((noinline)) static name name##_div(name a, name b) { return a / b; } \
    static void name##_out(name z) { \
        printf(" %.4Lf %.4Lf", (long double)__real__ z, (long double)__imag__ z); \
    }
DEFINE(cf, float)
DEFINE(cd, double)
DEFINE(cl, long double)

#define TEST(T, unit) do { \
    T a = 3 + 4 * (unit), b = 1 - 2 * (unit); \
    T##_out(T##_mul(a, b)); \
    T##_out(T##_div(a, b)); \
    T##_out(T##_va(1, a)); \
    T##_out(~a); \
    T c = a; \
    c -= b; \
    T##_out(c++); \
    c *= b; \
    c /= a; \
    T##_out(c); \
    printf(" %d %d %d %d %d\n", a == b, a != b, (int)a, !!a, (_Bool)(unit)); \
} while (0)

static cd init = (1 + 2 * I) * (3 + 4 * I);
static struct { char c; cf z; } s = { 4, 2.25 + 3.0i };
static cl extended = 3.0Li;
static int calls;
static cd next(void) { ++calls; return init; }

int main(void) {
    _Static_assert(sizeof(cl) == 2 * sizeof(long double), "size");
    _Static_assert(_Alignof(cd) == _Alignof(double), "alignment");
    TEST(cf, 1.0fi);
    TEST(cd, 1.0i);
    TEST(cl, 1.0Li);
    cd z = next() + __builtin_complex(2.0, -3.0);
    __real__ z += 3;
    __imag__ z = -__imag__ z;
    cd_out(z);
    cf_out(s.z);
    cl_out(extended);
    printf(" %d %d\n", calls, _Generic((z + 1.0L), cl: 1, default: 0));
    cf conjugate = __builtin_conjf(3.0f + 4.0fi);
    cd power = __builtin_cpow(conjugate, 2);
    printf("%.3f %.3f %.3Lf\n", __real__ power, __imag__ power, __builtin_cabsl(3.0L + 4.0Li));
    return calls != 1;
}
