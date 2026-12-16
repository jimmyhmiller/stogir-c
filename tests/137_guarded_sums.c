// Reassociate only the outer addition of an integer sum. In particular
// the previous value may not reappear in a term or an address.
extern int printf(const char *, ...);
#define KEEP static __attribute__((noinline))
typedef unsigned U;

KEEP void sum(U *d, const U *a, U n)
{
    for (U i = 0; i < n; ++i) *d += a[i];
}

KEEP void dot(U *d, const U *a, const U *b, int n)
{
    *d = 0xbabecafeu;
    for (int i = 0; i < n; ++i) *d += a[i] * b[i];
}

// A short or negative bound still requires the first update. A failed
// length check must enter the scalar loop with its original seed.
KEEP void post(U *d, const U *a, const U *b, long n)
{
    long i = 0;
    do {
        *d += a[i] * b[i];
        ++i;
    } while (i < n);
}

KEEP void halves(U *d, const short *a, const short *b, unsigned long n)
{
    for (unsigned long i = 0; i < n; ++i) *d += a[i] * b[i];
}

KEEP void masked(U *d, const U *a, const U *b, U n)
{
    for (U i = 0; i < n; ++i) *d += ((a[i] >> 3) & 31) * (b[i] & 127);
}

KEEP void dependent(U *d, const U *a, U n)
{
    for (U i = 0; i < n; ++i) *d += (*d ^ a[i]);
}

KEEP void strided(U *d, const U *a, U n, U start)
{
    for (U i = 0; i < n; ++i) *d += a[start+i];
}

KEEP void ordered(float *d, const float *a, U n)
{
    for (U i = 0; i < n; ++i) *d += a[i];
}

int main(void)
{
    U h = 19, v[256];
    short s[64], t[64];
    float f[64];
    sum(0, 0, 0);
    halves(0, 0, 0, 0);
    dot(v, 0, 0, -3);
    h += v[0];
    for (U i = 0; i < 64; ++i) {
        s[i] = (int)(i * 1009) - 32768;
        t[i] = (int)(i * 719) - 31163;
        f[i] = i % 3 == 0 ? 16777216.0f : i % 3 == 1 ? 1.0f : -16777216.0f;
    }
    // The sum of these two signed products is 0x80000000. The
    // accumulator is unsigned and must retain that low word.
    s[1] = t[0] = t[1] = -32768;
    for (U n = 0; n <= 63; ++n) {
        U pos[] = {0, 31, 32, 33, 32+n/2, 31+n, 32+n, 127, 128, 130, 127+n, 128+n, 255};
        for (U j = 0; j < sizeof pos / sizeof *pos; ++j) {
            for (U i = 0; i < 256; ++i) v[i] = (i+n+1) * 0x85ebca6bu;
            U *d = v + pos[j];
            sum(d, v+32, n);
            h = h * 31 + *d;
            dot(d, v+32, v+128, n);
            h = h * 31 + *d;
            post(d, v+32, v+128, (int)n - 8);
            h = h * 31 + *d;
            halves(d, s, t, n);
            h = h * 31 + *d;
            masked(d, v+32, v+128, n);
            h = h * 31 + *d;
            dependent(d, v+32, n);
            h = h * 31 + *d;
            strided(d, v+32, n, 1);
            for (U i = 0; i < 256; ++i) h = 37*h + v[i];
        }
        float x = 0;
        ordered(&x, f, n);
        h = 31*h + (U)x;
    }
    printf("%u\n", h);
}
