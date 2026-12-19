#include <math.h>
#include <stdio.h>

#define KEEP __attribute__((noinline))

/* Asked for twice, alone and as one of two that one call gives. */
KEEP double repeated(double x, double y)
{
    double u = exp(2 * x) * sin(3 * x) * sin(3 * y);
    double v = exp(2 * x) * cos(3 * x) * sin(3 * y);
    return u - v;
}

/* Once for a loop that does not change it, and once each round for one that does. */
KEEP double steady(double x, const double *a, int n)
{
    double s = 0;
    for (int i = 0; i < n; i++) s += a[i] * tan(x) + cos(a[i]) * sin(a[i]);
    return s;
}

/* Only on the way that wants it, before where ways meet. */
KEEP double seldom(double x, int c, double *p)
{
    double r = 1;
    if (c) r = cos(x);
    *p = r;
    return r + (c > 1 ? sin(x) : 0);
}

/* Of what memory holds before and after a write. */
KEEP double written(double *a, int n)
{
    double s = 0;
    for (int i = 0; i < n; i++) {
        double q = exp(a[i]);
        a[i] = q;
        s += log(q + 1) + exp(a[i] / 16);
    }
    return s;
}

KEEP float narrow(float x) { return sinf(x) * sinf(x) + cosf(x) + atan2f(x, 2) + atan2f(x, 2); }
KEEP double nested(double x) { return sin(sin(cos(x))) + cos(sin(cos(x))); }
KEEP double ignored(double x) { sin(x); log(x); return x; }

KEEP double power(double x, int which)
{
    switch (which) {
    case 0: return pow(x, 2);
    case 1: return pow(x, 1);
    case 2: return pow(x, -1);
    case 3: return pow(x, 0.5);
    case 4: return pow(x, 0);
    default: return pow(x, 3);
    }
}

int main(void)
{
    double a[7] = { 0.25, -1, 2, 0.5, 1.5, -0.125, 0 }, at;
    printf("%.12g %.12g\n", repeated(0.3, 0.7), repeated(-1, 2));
    printf("%.12g %.12g\n", steady(0.4, a, 7), steady(0.4, a, 0));
    for (int c = 0; c < 3; c++) printf("%.12g %.12g\n", seldom(0.6, c, &at), at);
    printf("%.12g %.12g\n", written(a, 7), a[6]);
    printf("%.6g %.12g %g\n", narrow(0.8f), nested(0.9), ignored(-1));
    double of[] = { 3, 0.0, -0.0, INFINITY, -INFINITY, -4, 2.25 };
    for (int i = 0; i < 7; i++) {
        for (int w = 0; w < 6; w++) printf("%g ", power(of[i], w) != power(of[i], w) ? 99 : power(of[i], w));
        printf("%d\n", !!signbit(power(of[i], 3)) && power(of[i], 3) == 0);
    }
    return 0;
}
