// Read and write through byte buffers so even a one-byte overlap is
// defined. The output may intersect two neighboring vector groups or
// meet the two streams in a different order.
extern int printf(const char *, ...);
typedef unsigned U;
typedef unsigned short Half;
typedef unsigned char Byte;
#define KEEP static __attribute__((noinline))

KEEP void accumulate(Byte *d, const Byte *a, const Byte *b, U n)
{
    for (U i = 0; i < n; ++i) {
        U t, x;
        Half y;
        __builtin_memcpy(&t, d, sizeof t);
        __builtin_memcpy(&x, a+i*sizeof x, sizeof x);
        __builtin_memcpy(&y, b+i*sizeof y, sizeof y);
        t += x*y;
        __builtin_memcpy(d, &t, sizeof t);
    }
}

// The last input never advances. An overlapping write can affect
// every subsequent iteration, so no prefix can skip those stores.
KEEP void fixed(U *d, const U *a, const U *b, U n)
{
    for (U i = 0; i < n; ++i) *d += a[i] * *b;
}

int main(void)
{
    Byte v[384];
    U h = 91, w[128];
    accumulate(0, 0, 0, 0);
    for (U n = 0; n <= 71; ++n) {
        for (U pos = 0; pos < 335; ++pos) {
            for (U i = 0; i < sizeof v; ++i) v[i] = (i+13)*(n+71) + pos;
            accumulate(v+pos, v+37, v+149, n);
            for (U i = 0; i < sizeof v; ++i) h = h * 37 + v[i];
        }
        for (U i = 0; i < 128; ++i) w[i] = i*0x43ba735du + n;
        fixed(w+45, w+4, w+45, n);
        fixed(w+31, w+4, w+45, n);
        fixed(w+95, w+4, w+45, n);
        for (U i = 0; i < 128; ++i) h = h * 73 + w[i];
    }
    printf("%u\n", h);
}
