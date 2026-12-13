// The _FloatN arithmetic types take distinct paths through _Generic,
// __builtin_tgmath, complex arithmetic and the variadic calling convention.
#include <stdarg.h>
#define TYPE(x, T) __builtin_types_compatible_p(__typeof__(x), T)
_Static_assert(TYPE(1.0f32, _Float32) && TYPE(1.0f64, _Float64), "literal types");
_Static_assert(TYPE(1.0f32x, _Float32x) && TYPE(1.0f64x, _Float64x), "extended types");
_Static_assert(TYPE(__builtin_huge_valf32(), _Float32), "special constant");
_Static_assert(!TYPE(1.0f32, float) && !TYPE(1.0f64, double), "distinct real types");

static volatile _Float32 values[] = {
    __builtin_nanf32(""), -__builtin_inff32(), 2.0f32, 0x1p-149f32, -0.0f32
};

__attribute__((noinline)) static _Float32 add(_Float32 a, ...) {
    va_list ap;
    va_start(ap, a);
    _Float32 b = va_arg(ap, _Float32);
    va_end(ap);
    return a + b;
}

static float simple(float x) { return x + 10; }
static double wide(double x) { return x + 20; }
static _Float32 distinct(_Float32 x) { return 30 * x + 1; }
#define MATH(x) __builtin_tgmath(simple, wide, distinct, (x))

int main(void) {
    int n = 0;
    for (int i = 1; i <= 5; i++) {
        int k = __builtin_fpclassify(11, 22, 33, 44, 55, values[n++]);
        if (k != i * 11 || n != i) return 1;
    }
    _Complex _Float32 z = __builtin_complex(3.0f32, 4.0f32);
    if (z != 3.0f32 + 4.0if32 || __imag__ z != 4.0f32) return 2;
    if (add(3.0f32, values[2]) != 5) return 3;
    if (MATH(values[2]) != 61 || MATH(1.0f) != 11 || MATH(2.0) != 22) return 4;
    if (_Generic(1.0f32, float: 0, _Float32: 1, default: 0) != 1) return 5;
    if (sizeof(_Float32x) != sizeof(double) || sizeof(_Float64x) != sizeof(long double)) return 6;
    return 0;
}
