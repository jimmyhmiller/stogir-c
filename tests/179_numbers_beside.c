// Numbers said where they are used, what is not a number, and whole parts of numbers.
#include <stdio.h>
#include <math.h>
#define F __attribute__((noinline))
F double a1(double x) { return x * 3.7 + 1.1; }
F float a2(float x) { return 2.5f - x / 3.3f; }
F double a3(double x) { return -x; }
F float a4(float x) { return -x; }
F double a5(double x) { return fabs(x) * 1.0; }
F float a6(float x) { return fabsf(x) - 0.0f; }
F int a7(double x) { return x < 2.5; }
F int a8(float x) { return x >= 2.5f; }
F int a9(double x) {
    if (x != x) return 1;
    if (x == 4.25) return 2;
    if (x > 1e9) return 3;
    return x != 0.5;
}
F int b1(double x, int a, int b) { return x > 1.5 ? a : b; }
F int b2(float x, int a, int b) { return x <= 1.5f ? a : b; }
F double b3(double x) {
    x = sin(x) * 1.7;
    x = cos(x) * 1.7 + 0.3;
    return x - 1.7;
}
F double b4(double *p, int n) {
    double s = 0.1;
    for (int i = 0; i < n; i++) {
        s = s * 0.99 + sin(p[i]) * 1.25 - 0.75;
        if (s > 3.5) s /= 3.1;
    }
    return s;
}
F double b5(double x) { return x + -0.0; }
F double b6(double x) { return x - 0.0; }
F double b7(double x) { return 1.0 * x / 1.0; }
F int b8(float x) { return x == x; }
double c1(double x) { return (double)(int)x; }
double c2(double x) { return (double)(long)x; }
float c3(float x) { return (float)(int)x; }
float c4(float x) { return (float)(long)x; }
double c5(float x) { return (double)(int)x; }
float c6(double x) { return (float)(int)x; }
double c7(double x, int *p) {
    int k = (int)x;
    *p = k;
    return x - k;
}
__attribute__((noinline)) void car(int n, double radix, double ri, double f, double *d, int *out) {
    int j, carry, carry1, carry2;
    double x;
    carry = 0;
    for (j = n; j >= 1; j--) {
        x = f * d[j] + carry + 0.5;
        x *= ri;
        carry1 = ((int)x) - 1;
        x = radix * (x - carry1);
        carry2 = (int)x;
        x = radix * (x - carry2);
        out[j] = (int)x;
        carry = carry1 + carry2;
    }
    out[0] = carry;
}
int main(void) {
    double v[] = {0, -0.0, .5, -1.5, 2.5, 4.25, 1e10, -1e300, NAN, INFINITY};
    for (int i = 0; i < 10; i++) {
        double x = v[i];
        printf("%g %g %g %g %g %g %d %d %d %d %d %g %g %g %g %g %d\n", a1(x), a2(x), a3(x), a4(x), a5(x),
               a6(x), a7(x), a8(x), a9(x), b1(x, 3, 4), b2(x, 3, 4), x == x ? b3(x) : 0, b4(v, i < 6 ? i : 6),
               b5(x), b6(x), b7(x), b8(x));
    }
    for (int i = 0; i < 6; i++) {
        int k = 0;
        double x = v[i] * 1000.3;
        printf("%g %g %g %g %g %g %g %d\n", c1(x), c2(x), c3(x), c4(x), c5(x), c6(x), c7(x, &k), k);
    }
    double d[9];
    int o[9];
    for (int i = 0; i < 9; i++) d[i] = i * 37 % 11;
    car(8, 100, .01, 3, d, o);
    for (int i = 0; i < 9; i++) printf("%d ", o[i]);
    printf("\n");
}
