// Contiguous outputs, signed lags and coefficients at fixed offsets.
// Exercise the same loops with and without loop-carried memory dependencies.
extern int printf(const char *, ...);
#define KEEP __attribute__((noinline))

KEEP void predict(const int *x, const int *c, int *y, unsigned n, int shift)
{
    for (int i = 0; i < (int)n; ++i)
        y[i] = x[i] - ((int)((unsigned)c[0] * (unsigned)x[i - 1]) >> shift);
}

KEEP int residual(const int *x, const int *c, int *y, unsigned n, int shift)
{
    int sum = 47;
    for (int i = 0; i < (int)n; ++i) {
        sum = c[11] * x[i - 12] + c[10] * x[i - 11] + c[9] * x[i - 10];
        sum += c[8] * x[i - 9] + c[7] * x[i - 8] + c[6] * x[i - 7];
        sum += c[5] * x[i - 6] + c[4] * x[i - 5] + c[3] * x[i - 4];
        sum += c[2] * x[i - 3] + c[1] * x[i - 2] + c[0] * x[i - 1];
        y[i] = x[i] - (sum >> shift);
    }
    return sum;
}

KEEP void constant_shift(const int *x, const int *c, int *y, unsigned n)
{
    for (int i = 0; i < (int)n; ++i)
        y[i] = (c[-1] * x[i - 2] + c[2] * x[i - 1]) >> 5;
}

KEEP void strided(const int *x, const int *c, int *y, unsigned n, int shift)
{
    for (int i = 0; i < (int)n; ++i)
        y[i] = (c[0] * x[i * 2 - 1]) >> shift;
}

KEEP void observed(const int *x, const volatile int *c, int *y, unsigned n, int shift)
{
    for (int i = 0; i < (int)n; ++i)
        y[i] = (c[0] * x[i - 1]) >> shift;
}

static unsigned digest(unsigned v, const int *a)
{
    for (int i = 0; i < 336; i++) v = (v ^ (unsigned)a[i]) * 16777619u;
    return v;
}

int main(void)
{
    int a[336], shifts[] = {0, 1, 3, 12, 31};
    int *x = a + 29, *c = a + 199, *y = a + 239;
    unsigned v = 0;
    predict(0, 0, 0, 0, 0);
    for (int n = -1; n <= 81; ++n) {
        for (int k = 0; k < 5; ++k) {
            int s = shifts[k];
            for (int j = 0; j < 336; ++j) a[j] = (j * j + 17 * n + 71) % 239 - 115;
            predict(x, c, y, n, s);
            v = digest(v, a);
            v += residual(x, c, y, n, s);
            v = digest(v, a);
            constant_shift(x, c, y, n);
            v = digest(v, a);
            observed(x, c, y, n, s);
            v = digest(v, a);
            strided(x, c, y, n, s);
            v = digest(v, a);
        }
        // Include a coefficient clobbered late in the loop and overlap
        // with the oldest sample. A large shift bounds every recurrence.
        int offsets[] = {-12, -1, 0, 1, 3, 16, 101, 169, 170, 171};
        for (int j = 0; j < 10; ++j) {
            for (int i = 0; i < 336; ++i) a[i] = (43 * i + n + 1) % 311 - 155;
            predict(x, c, x + offsets[j], n, 8);
            v = digest(v, a);
            for (int i = 0; i < 336; ++i) a[i] = (7 * i + n + 1) % 39 - 19;
            v += residual(x, c, x + offsets[j], n, 9);
            v = digest(v, a);
        }
    }
    printf("%u\n", v);
    return 0;
}
