// A locally accumulated product may leave the loop as a full word,
// an extended word, or the value just before the final scalar update.
extern int printf(const char *, ...);
#define KEEP static __attribute__((noinline))
typedef unsigned U;
typedef unsigned long N;
typedef unsigned short H;
typedef short S;

KEEP U dot(const S *a, const S *b, N n, U seed)
{
    for (N i = 0; i < n; ++i) seed += a[i] * b[i];
    return seed;
}

KEEP N positive(const H *a, const H *b, U n, U seed)
{
    for (U i = 0; i < n; ++i) seed += (U)a[i] * b[i];
    return seed;
}

KEEP long squares(const S *a, int n, int seed)
{
    for (int i = 0; i < n; ++i) seed += a[i] * a[i];
    return seed;
}

KEEP U previous(const S *a, const H *b, U n, U sum)
{
    U old = sum;
    for (U i = 0; i < n; ++i) {
        old = sum;
        sum += (U)a[i] * b[i];
    }
    return old ^ (sum * 37);
}

KEEP N full(const H *a, const H *b, N n, N seed)
{
    for (N i = 0; i < n; ++i) seed += (N)a[i] * b[i];
    return seed;
}

KEEP U dependent(const H *a, N n, U sum)
{
    for (N i = 0; i < n; ++i) sum += (sum >> 3) * a[i];
    return sum;
}

int main(void)
{
    S a[132], b[132], small[132];
    H x[132], y[132];
    N h = 0x1ffffffc9ul;
    for (U i = 0; i < 132; ++i) {
        x[i] = 65535u - i * 1237u;
        y[i] = 65535u - i * 79u;
        a[i] = (int)x[i] - 32768;
        b[i] = (int)y[i] - 32768;
        small[i] = (int)(i % 61) - 30;
    }
    a[0] = a[1] = b[0] = b[1] = -32768;
    for (U n = 0; n <= 131; ++n) {
        h = h * 37 + dot(a, b, n, (U)h);
        h = h * 37 + positive(x, y, n, (U)h);
        h = h * 37 + squares(small, (int)n, -90000);
        h = h * 37 + previous(a+1, y, n, (U)h);
        h = h * 37 + full(x, y, n, h);
        h = h * 37 + dependent(y, n, (U)h);
    }
    printf("%lu\n", h);
    return 0;
}
