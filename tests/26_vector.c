#include <stdio.h>
#include <stdint.h>

static __attribute__((noinline)) void axpy(double *d, const double *x,
                                            double a, int first, int n) {
    for (int i = first; i < n; ++i) d[i] += a * x[i];
}
static __attribute__((noinline)) void combine(float *z, const float *x,
                                               const float *y, int n) {
    for (int i = 0; i < n; ++i) z[i] = (x[i] - y[i]) / 2.0f;
}
static __attribute__((noinline)) int scan(unsigned char *p, int n) {
    int zero = 0, nonzero = 0, sum = 0, hits = 7;
    for (int i = 0; i < n; i++) if (!p[i]) zero++;
    for (int i = 0; i < n; i++) if (p[i]) nonzero++;
    for (int i = 0; i < n; i++) hits += p[i] == 0;
    for (int i = 0; i < n; i++) sum += p[i];
    return zero * 13 + nonzero * 5 + hits + sum;
}

int main(void) {
    double d[170];
    float a[170], b[170];
    unsigned char t[170];
    uint64_t res = 0;
    for (int n = -1; n < 151; ++n) {
        for (int i = 0; i < 170; ++i) {
            d[i] = i % 11;
            a[i] = i + 3;
            b[i] = i % 7;
            t[i] = (unsigned char)(i % 5);
        }
        // A forward dependence, same-base operation and a backward dependence.
        axpy(d + 2, d + 1, 0.5, 2, n);
        axpy(d + 3, d + 3, 0.5, 0, n);
        axpy(d, d + 2, 2.0, 1, n);
        axpy(d + 6, d, 0.25, 1, n);
        combine(a + 1, a, b, n);
        combine(b + 2, a + 1, b + 2, n);
        res = res * 17 + (unsigned)scan(t + 1, n);
        for (int i = 0; i < 170; ++i) {
            int x = (int)(d[i] * 16 + a[i] * 8 + b[i] * 8);
            res = res * 131 + (unsigned)x;
        }
    }
    printf("%llu\n", (unsigned long long)res);
}
