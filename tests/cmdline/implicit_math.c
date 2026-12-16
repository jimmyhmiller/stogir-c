// Permissive C modes accept missing prototypes. The return type and
// argument conversions must still agree with the hosted math library.
#define IS(call, type) __builtin_types_compatible_p(__typeof__(call), type)

#if defined(OTHER_DECLARATIONS)
// These declarations do not describe hardware square root or absolute
// value. Check compilation only, without linking to the math library.
extern int sqrt(double);
extern double fabs(int);
extern int fabsf(int);
extern float sqrtf(double);

double other(double arg)
{
    return sqrt(arg) + fabs(9) + fabsf(4) + sqrtf(arg);
}
#elif defined(DISABLED)
typedef char implicit_int[(IS(sqrt(7.0), int) && IS(fabs(2.0), int)) ? 1 : -1];
#else
static float magnitude(float x)
{
    return fabs(x);
}

static int root(double x)
{
    return sqrt(x);
}

int main(void)
{
    volatile float f = -6.25f;
    volatile double d = 81.0;
    if (!IS(fabs(f), double) || !IS(sqrt(81), double) ||
        !IS(sqrtf(d), float) || !IS(fabsf(d), float) ||
        !IS(sqrtl(f), long double) || !IS(fabsl(4), long double))
        return 1;
    if (magnitude(f) != 6.25f || root(d) != 9)
        return 2;
    if (sqrt(16) != 4.0 || sqrtf(d) != 9.0f || fabsf(-3) != 3.0f)
        return 3;
    if (sqrtl(d) != 9.0L || fabsl(f) != 6.25L)
        return 4;
    if (copysign(2, f) != -2.0 || copysignf(f, d) != 6.25f ||
        copysignl(d, f) != -81.0L)
        return 5;
    return 0;
}
#endif
