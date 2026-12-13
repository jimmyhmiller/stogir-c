// Adjacent floating-point stores, including aliases and ordered accesses.
#include <stdio.h>
#include <stdint.h>

#define OUTLINE __attribute__((noinline))

static OUTLINE void transform(double *p, double factor, double a, double b) {
    p[0] = (p[0] * factor + a) / b;
    p[1] = (p[1] * factor + b) / a;
}

static OUTLINE void crossed(double *p, const double *q) {
    p[0] = (p[0] - q[1]) * 2;
    p[1] = (p[1] - q[0]) * 2;
}

static OUTLINE void shifted(double *p, const double *q) {
    p[0] = (q[0] + p[0]) * q[1];
    p[1] = (q[1] + p[1]) * q[2];
}

static OUTLINE void ordered(volatile double *p, volatile double *q) {
    p[0] = q[0] * 3.5;
    p[1] = q[1] * 3.5;
}

static OUTLINE void scale(double *p, double f) {
    p[0] *= f;
    p[1] *= f;
}

static void show(const double *p) {
    union { double d; uint64_t u; } a, b;
    a.d = p[0];
    b.d = p[1];
    printf("%016llx %016llx\n", (unsigned long long)a.u, (unsigned long long)b.u);
}

int main(void) {
    double a[6] = { 1.25, 2.5, -4.5, -0.0, 0.0, 6.25 };
    scale(a+3, -1);
    show(a+3);
    for (int i = 0; i < 3; i++) {
        transform(a+i, 3.5, 4, -2);
        show(a+i);
        crossed(a+i, a+i);
        show(a+i);
        shifted(a+1, a+i);
        show(a+1);
    }
    ordered(a+1, a);
    show(a+1);
    return 0;
}
