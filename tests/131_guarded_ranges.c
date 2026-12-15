// Check both sides of the range tests. All the words can legally
// alias, including both inputs of a rectangular product at once.
extern int printf(const char *, ...);
#define KEEP static __attribute__((noinline))
typedef unsigned U;

KEEP void product(U *out, const U *x, const U *y, U rows, U cols, U depth)
{
    for (U i = 0; i < rows; ++i)
        for (U j = 0; j < cols; ++j) {
            out[i*cols+j] = 0;
            for (U k = 0; k < depth; ++k)
                out[i*cols+j] += x[i*depth+k] * y[k*cols+j];
        }
}

KEEP void dot(U *p, const U *a, const U *b, U n)
{
    for (U i = 0; i < n; ++i)
        *p += a[i] * b[i];
}

KEEP void bytes(U *p, const unsigned char *a, U n)
{
    for (U i = 0; i < n; ++i)
        *p = *p * 17 + a[i];
}

KEEP void stride(U *p, const U *a, U n, U base, U step)
{
    for (U i = 0; i < n; ++i)
        *p = *p * 23 + a[base + step*i];
}

KEEP void first(U *p, const U *a, U n)
{
    U i = 0;
    do {
        *p += a[i];
        ++i;
    } while (i < n);
}

KEEP U checksum(U *a)
{
    U h = 11;
    for (U i = 0; i < 512; ++i) h = h * 73 + a[i];
    return h;
}

int main(void)
{
    U a[512], h = 123;
    U dims[] = {0, 1, 3, 4, 5, 7, 8, 9, 12, 15, 16, 17};
    dot(0, 0, 0, 0);
    product(0, 0, 0, 0, 19, 1);
    product(0, 0, 0, 3, 0, 1);
    for (U size = 0; size < sizeof dims / sizeof *dims; ++size) {
        U m = dims[size], rows = 5;
        for (U n = 0; n <= 11; ++n) {
            U positions[] = {0, 1, 2, 95, 96, 97, 96 + rows*n, 191, 192,
                             193, 191 + n*m, 192 + n*m, 399};
            for (U k = 0; k < sizeof positions / sizeof *positions; ++k) {
                U *out = a + positions[k];
                for (U i = 0; i < 512; ++i) a[i] = (i * 37 + n) ^ m;
                product(out, a + 96, a + 192, rows, m, n);
                product(out, a + 96, a + 96, rows, m, n);
                h = h * 59 + checksum(a);
                dot(out, a + 96, a + 192, m);
                first(out, a + 96, m);
                for (U byte = 0; byte < 4; ++byte)
                    bytes(out, (unsigned char *)a + 96 * sizeof(U) - byte, m);
                stride(out, a + 96, m, 1, n);
                stride(out, a + 96, m, 16, ~0u);
                h = h * 59 + checksum(a);
            }
        }
    }
    printf("%u\n", h);
}
