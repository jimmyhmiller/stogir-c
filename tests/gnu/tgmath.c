#include <math.h>
#include <tgmath.h>

#define TYPE(e, t) _Static_assert(_Generic((e), t: 1, default: 0), #e)
TYPE(sin(1.0f), float);
TYPE(sin(1), double);
TYPE(sqrt(0.0L), long double);
TYPE(sqrt(1.0f + 2.0f * I), float _Complex);
TYPE(pow(1.0f, 2), double);
TYPE(pow(1.0f, (double _Complex)0), double _Complex);
TYPE(pow((float _Complex)1, 2.0L), long double _Complex);
TYPE(fabs((float _Complex)0), float);
TYPE(fabs((long double _Complex)0), long double);
TYPE(conj(1.0f), float _Complex);
TYPE(creal(0), double);
TYPE(cimag(0.0L), long double);
TYPE(ilogb(1.0L), int);
TYPE(lround(1.0f), long);
TYPE(llrint(0), long long);
TYPE(ldexp(1.0f, 4), float);
TYPE(nexttoward(1.0f, 2.0L), float);
TYPE(scalbln(1.0f, 4L), float);
TYPE(fma(1.0f, 2, 3.0L), long double);
TYPE(remquo(7.0f, 2.0f, (int *)0), float);
TYPE(frexp(2.0f, (int *)0), float);
TYPE(fmax(sin(0.0f), cos(0.0f)), float);

int main(void)
{
    float a[] = { 1, 4, 9 };
    int n = 1, e = 0;
    if (sqrt(a[n++]) != 2 || n != 2) return 1;
    if (frexp(a[1], &e) != 0.5f || e != 3) return 2;
    if (ldexp(a[0], e) != 8) return 3;
    if (fma(a[0], a[1], a[2]) != 13) return 4;
    float _Complex z = 3.0f + 4.0f * I;
    if (fabs(z) != 5 || cimag(conj(z)) != -4) return 5;
    if (creal(pow(z, 2.0f)) < -7.01f || creal(pow(z, 2.0f)) > -6.99f) return 6;
    double (*fn)(double) = sin;
    return fn(0) != 0 || (sin)(0.0) != 0;
}
