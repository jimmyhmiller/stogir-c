// Counted reductions with signed, pointer-width and descending subscripts.
extern int printf(const char *, ...);
#define KEEP static __attribute__((noinline))
typedef unsigned U;
typedef unsigned long Size;

KEEP void signed_rows(U *out, const U *a, const U *b, int m, int n, int p)
{
    for (int i = 0; i < m; ++i)
        for (int j = 0; j < n; ++j) {
            out[i*n+j] = 0;
            for (int k = 0; k < p; ++k)
                out[i*n+j] += a[i*p+k] * b[k*n+j];
        }
}

KEEP void wide_rows(U *out, const U *a, const U *b, Size m, Size n, Size p)
{
    for (Size i = 0; i < m; ++i)
        for (Size j = 0; j < n; ++j) {
            out[i*n+j] = 0;
            for (Size k = 0; k < p; ++k)
                out[i*n+j] += a[i*p+k] * b[k*n+j];
        }
}

KEEP void strided(U *out, const U *a, const U *b, int n, int p, int step)
{
    for (int j = 0; j < n; ++j) {
        out[j] = 2;
        for (int k = 0; k < p; ++k)
            out[j] += a[k] * b[k*step+j];
    }
}

static U digest(U h, const U *v)
{
    for (Size i = 0; i < 512; ++i) h = h * 31 + v[i];
    return h;
}

int main(void)
{
    U v[512], h = 0;
    signed_rows(0, 0, 0, -1, 24, 8);
    signed_rows(0, 0, 0, 5, -1, 8);
    for (int n = 0; n <= 31; ++n) {
        for (int p = 0; p <= 9; ++p) {
            for (int i = 0; i < 512; ++i) v[i] = i * 0x93475123u + n;
            signed_rows(v, v + 100, v + 150, 3, n, -1);
            h = digest(h, v);
            signed_rows(v, v + 100, v + 150, 3, n, p);
            h = digest(h, v);
            wide_rows(v + 1, v + 100, v + 150, 3, n, p);
            h = digest(h, v);
            wide_rows(v + 128, v + 100, v + 150, 3, n, p);
            h = digest(h, v);
            strided(v, v + 100, v + 150, n, p, 32);
            h = digest(h, v);
            strided(v + 129, v + 100, v + 384, n, p, -32);
            h = digest(h, v);
        }
    }
    printf("%u\n", h);
}
