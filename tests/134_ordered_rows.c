// Parallel outputs may share loads, but must keep the scalar order of
// the updates within each output. The large terms make reordering visible.
extern int printf(const char *, ...);
#define KEEP static __attribute__((noinline))

KEEP void floats(float *out, const float *a, const float *b, int n, int depth)
{
    for (int j = 0; j < n; ++j) {
        out[j] = 0;
        for (int k = 0; k < depth; ++k)
            out[j] += a[k] * b[k*n+j];
    }
}

KEEP void doubles(double *out, const double *a, const double *b, unsigned n, unsigned depth)
{
    for (unsigned j = 0; j < n; ++j) {
        out[j] = 11;
        for (unsigned k = 0; k < depth; ++k)
            out[j] -= a[k] * b[k*n+j];
    }
}

static unsigned hash(unsigned h, const void *p, unsigned bytes)
{
    const unsigned char *v = p;
    while (bytes--) h = 31*h + *v++;
    return h;
}

int main(void)
{
    unsigned h = 137;
    float f[256];
    double d[256];
    float a[] = {0x1p26f, 1, -0x1p26f, 2, -4, 8, 1};
    double b[] = {0x1p55, 1, -0x1p55, 2, -4, 8, 1};
    for (int n = 1; n <= 29; ++n) {
        for (int k = 0; k <= 7; ++k) {
            for (int i = 0; i < 256; ++i) {
                int term = (i % n) * 3 - 17;
                f[i] = term;
                d[i] = term;
            }
            floats(f + 1, a, f + 32, n, k);
            doubles(d + 3, b, d + 32, n, k);
            h = hash(h, f, sizeof f);
            h = hash(h, d, sizeof d);
            // The second output is also the first input.
            floats(f + 31, a, f + 32, n, k);
            doubles(d + 31, b, d + 32, n, k);
            h = hash(h, f, sizeof f);
            h = hash(h, d, sizeof d);
        }
    }
    printf("%u\n", h);
}
