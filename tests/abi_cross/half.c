/* Compile the two halves with different compilers. Exercise both named
   and unnamed FP arguments, including arguments passed on the stack. */
#include <stdarg.h>

typedef _Float16 H;
typedef struct { H x, y, z; } triple;
typedef union { H h; unsigned short u; } bits;

_Static_assert(sizeof(H) == 2 && _Alignof(H) == 2, "binary16 layout");
_Static_assert(sizeof(triple) == 6, "three consecutive halves");
_Static_assert(_Generic(1.0f16, H: 1, default: 0), "literal type");
_Static_assert(_Generic(1.0f16 + 1, H: 1, default: 0), "integer conversion");

H passthrough(H value);
triple rotate(triple value);
H variadic(H first, ...);
H stack(H, H, H, H, H, H, H, H, H, H);
H narrow(double value);
double widen(H value);

#ifdef CALLEE
H passthrough(H value) { return value; }
triple rotate(triple v) { return (triple){v.z, v.x, v.y}; }
H variadic(H first, ...)
{
    va_list ap;
    va_start(ap, first);
    for (int i = 1; i <= 12; ++i) {
        H x = va_arg(ap, H);
        if (x != i) return -1;
        first += x;
    }
    va_end(ap);
    return first;
}
H stack(H a, H b, H c, H d, H e, H f, H g, H h, H i, H j)
{
    return a + b + c + d + e + f + g + h + 2 * i + 3 * j;
}
H narrow(double value) { return (H)value; }
double widen(H value) { return value; }
#else
int main(void)
{
    triple v = rotate((triple){-1.25f16, 0.0f16, 2.5f16});
    if (v.x != 2.5 || v.y != -1.25 || v.z != 0) return 1;
    if (stack(1,2,3,4,5,6,7,8,9,10) != 84) return 2;
    if (variadic(1, 1.f16, 2.f16, 3.f16, 4.f16, 5.f16, 6.f16, 7.f16,
                 8.f16, 9.f16, 10.f16, 11.f16, 12.f16) != 79) return 3;
    for (unsigned i = 0; i < 65536; ++i) {
        bits x = {.u = i}, y = {.h = passthrough(x.h)};
        if (y.u != i) return 4;
        if ((i & 0x7c00) != 0x7c00) {
            double d = widen(x.h);
            if (d != (double)x.h) return 5;
            y.h = narrow(d);
            if (y.u != i) return 6;
        }
    }
    /* One binary64 ULP above a tie, which binary32 would round down. */
    if (narrow(0x1.0020000000001p0) != 0x1.004p0) return 7;
    if (narrow(0x1p-25) != 0 || narrow(0x1.0000000000001p-25) != 0x1p-24) return 8;
    return 0;
}
#endif
