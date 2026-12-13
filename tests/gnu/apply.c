/* Forward a mix of named and anonymous arguments, including the two
   register banks and stack overflow arguments on x86-64. */
#include <stdarg.h>

typedef struct { long a; double b; } pair;
typedef struct { long x[4]; } large;
typedef void (*untyped)(void);

static volatile int calls;
static __attribute__((noinline)) void clobber(int n) { calls += n; }

static long sum(int a, int b, int c, int d, int e, int f, int g, int h)
{
    return a + 2*b + 3*c + 4*d + 5*e + 6*f + 7*g + 8*h;
}

__attribute__((noinline)) static long forward(int a, int b, int c, int d,
                                              int e, int f, int g, int h)
{
    clobber(1);
    void *args = __builtin_apply_args();
    __builtin_return(__builtin_apply((untyped)sum, args, 32));
}

static double total(double a, double b, double c, double d, double e,
                    double f, double g, double h, double i)
{
    return a + b + c + d + e + f + g + h + i;
}

__attribute__((noinline)) static double variadic(double a, ...)
{
    va_list ap;
    va_start(ap, a);
    if (va_arg(ap, double) != 2.25)
        return -1;
    va_end(ap);
    clobber(2);
    __builtin_return(__builtin_apply((untyped)total, __builtin_apply_args(), 72));
}

static pair change(pair p, int n)
{
    p.a += n;
    p.b *= n;
    return p;
}

__attribute__((noinline)) static pair mixed(pair p, int n)
{
    __builtin_return(__builtin_apply((untyped)change, __builtin_apply_args(), 24));
}

static large create(long v) { return (large){{v, 1, 2, v+1}}; }

__attribute__((noinline)) static large big(long v)
{
    __builtin_return(__builtin_apply((untyped)create, __builtin_apply_args(), 16));
}

static long double precise(long double a, int b) { return a + b; }

__attribute__((noinline)) static long double extended(long double a, int b)
{
    __builtin_return(__builtin_apply((untyped)precise, __builtin_apply_args(), 24));
}

int main(void)
{
    if (forward(1,2,3,4,5,6,7,8) != 204) return 1;
    if (variadic(1.0,2.25,3.0,4.0,5.0,6.0,7.0,8.0,9.0) != 45.25) return 2;
    pair p = mixed((pair){12, 2.25}, 3);
    if (p.a != 15 || p.b != 6.75) return 3;
    large r = big(31);
    if (r.x[0] != 31 || r.x[1] != 1 || r.x[2] != 2 || r.x[3] != 32) return 4;
    if (extended(2.25L, 3) != 5.25L) return 5;
    return calls != 3;
}
