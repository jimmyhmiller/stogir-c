/* The rounded products are exactly one. The fused operations retain
   the small residual, including on the scalar tail of the vector loop. */
#define KEEP static __attribute__((noinline))

KEEP void add(double *restrict d, const double *restrict b, double a, int n)
{
    for (int i = 0; i < n; ++i) d[i] += b[i] * a;
}

KEEP void sub(float *restrict d, const float *restrict b, float a, int n)
{
    for (int i = 0; i < n; ++i) d[i] -= a * b[i];
}

KEEP double scalar(double a, double b, double c) { return a * b + c; }

int main(void)
{
    double x[257], y[257];
    float m[257], n[257];
    for (int i = 0; i < 257; i++) {
        x[i] = -1;
        y[i] = 1.0 - 0x1p-27;
        m[i] = 1;
        n[i] = 1.0f - 0x1p-13f;
    }
    add(x, y, 1.0 + 0x1p-27, 257);
    sub(m, n, 1.0f + 0x1p-13f, 257);
    double dx = 0;
    float dm = 0;
#if defined(__aarch64__) && defined(EXPECT_FUSED)
    dx = -0x1p-54;
    dm = 0x1p-26f;
#endif
    for (int i = 0; i < 257; ++i) {
        if (x[i] != dx) return 1;
        if (m[i] != dm) return 2;
    }
    return scalar(1.0 + 0x1p-27, y[0], -1.0) != dx ? 3 : 0;
}
