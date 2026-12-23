// A product and the sum it is in are rounded once where one expression has both, and nowhere
// else: bit for bit as Clang does it at -O0, and so at every level.
#include <stdio.h>
#include <string.h>

#define MANY 67

static double bits(double x) {
    unsigned long long u;
    memcpy(&u, &x, sizeof u);
    printf("%016llx ", x == x ? u : 1ull);
    return x;
}

#define SHAPES(T, name)                                                                             \
    static __attribute__((noinline)) void name##_shapes(T a, T b, T c, T d) {                       \
        T t = a * b, u = c;                                                                         \
        bits(a * b + c); bits(c + a * b); bits(a * b - c); bits(c - a * b); bits(-(a * b) + c);     \
        bits(-(a * b) - c); bits(+(a * b) + c); bits((a * b) + c); bits(-a * b + c);                \
        bits(a * b + c * d); bits(a * b - c * d); bits(a * b * c + d); bits(a * (b * c + d) + a);   \
        bits(t + c); bits(c - t); bits((T)(a * b) + c); bits((d, a * b) + c);                       \
        bits((t = a * b) + c); bits(a * 3 + b); bits((T)0.1 * (T)0.3 + a);                          \
        u += a * b; bits(u); u -= c * d; bits(u); u = a * b; u += c; bits(u);                       \
        bits(a * b + c + d); bits(a + b * c + d * a);                                               \
        puts(#name);                                                                                \
    }                                                                                               \
    static __attribute__((noinline)) T name##_dot(const T *x, const T *y, int n, T s) {             \
        for (int i = 0; i < n; i++) s += x[i] * y[i];                                               \
        return s;                                                                                   \
    }                                                                                               \
    static __attribute__((noinline)) T name##_less(const T *x, const T *y, int n, T s) {            \
        for (int i = 0; i < n; i++) s -= x[i] * y[i];                                               \
        return s;                                                                                   \
    }                                                                                               \
    static __attribute__((noinline)) T name##_some(const T *x, const T *y, int n, T s) {            \
        for (int i = 0; i < n; i++) if (x[i] > y[i]) s += x[i] * y[i];                              \
        return s;                                                                                   \
    }                                                                                               \
    static __attribute__((noinline)) T name##_apart(const T *x, const T *y, int n, T s) {           \
        for (int i = 0; i < n; i++) { T p = x[i] * y[i]; s += p; }                                  \
        return s;                                                                                   \
    }                                                                                               \
    static __attribute__((noinline)) T name##_paired(const T *x, const T *y, int n, T s) {          \
        for (int i = 0; i + 1 < n; i += 2) s += x[i] * y[i] - x[i + 1] * y[i + 1];                  \
        return s;                                                                                   \
    }                                                                                               \
    static __attribute__((noinline)) void name##_each(T *restrict z, const T *x, const T *y, int n, T k) { \
        for (int i = 0; i < n; i++) z[i] = k - x[i] * y[i] + z[i] * k;                              \
    }                                                                                               \
    static __attribute__((noinline)) void name##_four(T *restrict z, const T *x, const T *y) {      \
        z[0] = x[0] * y[0] + z[0]; z[1] = x[1] * y[1] + z[1];                                       \
        z[2] = x[2] * y[2] + z[2]; z[3] = x[3] * y[3] + z[3];                                       \
    }                                                                                               \
    static void name##_all(void) {                                                                  \
        static T x[MANY], y[MANY], z[MANY];                                                         \
        for (int i = 0; i < MANY; i++) { x[i] = next(); y[i] = next(); z[i] = next(); }             \
        for (int i = 0; i + 3 < MANY; i += 4) name##_shapes(x[i], y[i], z[i], x[i + 1]);            \
        for (int n = 0; n <= MANY; n += 1 + n / 3) {                                                \
            bits(name##_dot(x, y, n, z[0])); bits(name##_less(x, y, n, z[1]));                      \
            bits(name##_some(x, y, n, z[2])); bits(name##_apart(x, y, n, z[3]));                    \
            bits(name##_paired(x, y, n, z[4]));                                                     \
        }                                                                                           \
        name##_each(z, x, y, MANY, x[5]); name##_four(z, x, y);                                     \
        for (int i = 0; i < MANY; i++) bits(z[i]);                                                  \
        puts("");                                                                                   \
    }

static unsigned seed = 12345;

static double next(void) {
    seed = seed * 1103515245 + 12345;
    double x = (int)(seed >> 4) - (1 << 27);
    return x / ((1 << (seed >> 28)) * 1000003.0);
}

SHAPES(double, wide)
SHAPES(float, narrow)

// Nothing of such a product is lost, fused or not.
static __attribute__((noinline)) double widened(const float *x, const float *y, int n, double s, double t) {
    for (int i = 0; i < n; i++) { s += (double)x[i] * y[i]; t -= (double)x[i] * y[i]; }
    return s * t;
}

#pragma STDC FP_CONTRACT OFF
static __attribute__((noinline)) double never(const double *x, const double *y, int n, double s) {
    for (int i = 0; i < n; i++) s += x[i] * y[i];
    return s + x[0] * y[1];
}

int main(void) {
    wide_all();
    narrow_all();
    float x[MANY], y[MANY];
    double a[MANY], b[MANY];
    for (int i = 0; i < MANY; i++) { x[i] = next(); y[i] = next(); a[i] = next(); b[i] = next(); }
    for (int n = 1; n < MANY; n += 5) { bits(widened(x, y, n, a[0], b[0])); bits(never(a, b, n, a[1])); }
    puts("");
    return 0;
}
