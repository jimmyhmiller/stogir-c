/* Keep the libm error path available for ordinary square roots, squares,
   reciprocals and half powers. The hot paths must evaluate x once too. */
#include <errno.h>
#include <math.h>

static volatile int visits;

#define OPERATIONS(T, suffix, root, power)                                 \
    __attribute__((noinline)) T apply##suffix(T x, int which) {           \
        switch (which) {                                                 \
            case 0: return root((++visits, x));                            \
            case 1: return power((++visits, x), (T)0.5);                  \
            case 2: return power((++visits, x), (T)-1.0);                 \
            default: return power((++visits, x), (T)2.0);                 \
        }                                                                \
    }

OPERATIONS(double, d, sqrt, pow)
OPERATIONS(float, f, sqrtf, powf)

#ifndef OPERATIONS_ONLY
/* The platform's library decides which errors set errno. Check that the
   output, including the sign of zero, agrees on both sides of each guard. */
static double (*volatile lib_root)(double) = sqrt;
static double (*volatile lib_pow)(double, double) = pow;
static float (*volatile lib_rootf)(float) = sqrtf;
static float (*volatile lib_powf)(float, float) = powf;

static int agrees(double x, double y) {
    if (isnan(x)) return isnan(y);
    return x == y && !!signbit(x) == !!signbit(y);
}

int main(void) {
    static const double inputs[] = {
        4.0, -4.0, 0.0, -0.0, 1.0, -1.0, INFINITY, -INFINITY, NAN,
        0x1p-1074, 0x1p-1022, 0x1p-512, 0x1p-511, 0x1p510,
        0x1p511, 0x1p512, 0x1p1023
    };
    static const float narrow[] = {
        4.0f, -4.0f, 0.0f, -0.0f, 1.0f, -1.0f, INFINITY, -INFINITY, NAN,
        0x1p-149f, 0x1p-126f, 0x1p-64f, 0x1p-63f, 0x1p62f,
        0x1p63f, 0x1p64f, 0x1p127f
    };
    static const double exponent[] = {0, 0.5, -1, 2};
    for (int k = 0; k != 4; ++k) {
        for (unsigned i = 0; i < sizeof inputs / sizeof *inputs; ++i) {
            double x = inputs[i];
            visits = 0;
            errno = 71;
            double a = applyd(x, k);
            int e = errno;
            errno = 71;
            double b = k ? lib_pow(x, exponent[k]) : lib_root(x);
            if (visits != 1 || errno != e || !agrees(a, b)) return 1 + k;
        }
        for (unsigned i = 0; i < sizeof narrow / sizeof *narrow; ++i) {
            float x = narrow[i];
            visits = 0;
            errno = 71;
            float a = applyf(x, k);
            int e = errno;
            errno = 71;
            float b = k ? lib_powf(x, exponent[k]) : lib_rootf(x);
            if (visits != 1 || errno != e || !agrees(a, b)) return 5 + k;
        }
    }
    return 0;
}
#endif
