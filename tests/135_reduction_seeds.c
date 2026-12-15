// Two shapes of a matrix update. A previous output must contribute
// exactly once even if the last group is shorter than a vector.
extern int printf(const char *, ...);
#define KEEP static __attribute__((noinline))
typedef unsigned U;

KEEP void update(U *dst, const U *a, const U *b, U n, U p)
{
    for (U j = 0; j < n; ++j)
        for (U k = 0; k < p; ++k)
            dst[j] += a[k] * b[k*n+j];
}

KEEP void local_sum(U *dst, const U *a, const U *b, U n, U p)
{
    for (U j = 0; j < n; ++j) {
        U sum = 91;
        for (U k = 0; k < p; ++k)
            sum += a[k] * b[k*n+j];
        dst[j] = sum;
    }
}

KEEP void add(double *dst, const double *a, const double *b, int n, int p)
{
    for (int j = 0; j < n; ++j)
        for (int k = 0; k < p; ++k)
            dst[j] += a[k] * b[k*n+j];
}

KEEP void sum(float *dst, const float *a, const float *b, int n, int p)
{
    for (int j = 0; j < n; ++j) {
        float x = 0;
        for (int k = 0; k < p; ++k)
            x += a[k] * b[k*n+j];
        dst[j] = x;
    }
}

static U digest(U h, const void *p, U n)
{
    const unsigned char *v = p;
    for (U i = 0; i < n; ++i) h = 37*h + v[i];
    return h;
}

int main(void)
{
    U u[512], h = 137;
    double d[512];
    float f[512];
    update(0, 0, 0, 17, 0);
    add(0, 0, 0, 11, -1);
    for (U n = 0; n <= 31; ++n) {
        for (U p = 0; p <= 11; ++p) {
            for (U i = 0; i < 512; ++i) {
                u[i] = (i+n) * 0x85ebca6bu;
                f[i] = (int)(u[i] % 31) - 15;
                // With overlapping updates this factor feeds the next
                // result up to 30 times. Keep all products exact with
                // either fused or separate multiplication and addition.
                d[i] = (int)(u[i] % 5) - 2;
            }
            update(u+1, u+36, u+54, n, p);
            add(d+1, d+36, d+54, n, p);
            sum(f+1, f+36, f+54, n, p);
            h = digest(h, u, sizeof u);
            h = digest(h, d, sizeof d);
            h = digest(h, f, sizeof f);
            local_sum(u+2, u+36, u+54, n, p);
            h = digest(h, u, sizeof u);
            update(u+55, u+36, u+54, n, p);
            add(d+55, d+36, d+54, n, p);
            sum(f+53, f+36, f+54, n, p);
            h = digest(h, u, sizeof u);
            h = digest(h, d, sizeof d);
            h = digest(h, f, sizeof f);
            local_sum(u+39, u+36, u+54, n, p);
            h = digest(h, u, sizeof u);
        }
    }
    printf("%u\n", h);
}
