// Byte-aligned fields of ordinary integer reads. Exercise extensions
// and shifts, single and shared reads, and stores that may alias.
extern int printf(const char *, ...);
#define KEEP static __attribute__((noinline))
typedef unsigned long U;

KEEP U low(const short *p)
{
    return *p & 255;
}

KEEP U middle(const int *p)
{
    return ((long)*p >> 8) & 65535;
}

KEEP U upper(const U *p)
{
    return (*p >> 24) & 0xffffffffUL;
}

KEEP U change(unsigned *p, unsigned *q, unsigned v)
{
    U x = *p;
    *q = v;
    return (x >> 8) & 255;
}

KEEP U shared(const short *p)
{
    long x = *p;
    return ((U)x << 32) | (x & 255);
}

KEEP U boundary(const short *p)
{
    // The second byte of this field comes from sign extension.
    return ((long)*p >> 8) & 65535;
}

KEEP U unaligned_field(const unsigned *p)
{
    return (*p >> 7) & 255;
}

KEEP U observe(volatile short *p, short v)
{
    unsigned a = *p & 255;
    *p = v;
    return 257 * a + ((*p >> 8) & 255);
}

int main(void)
{
    U h = 0x53545a51;
    unsigned a[2] = { 0x12345678, 0x98765432 };
    for (int i = 0; i < 4096; ++i) {
        short s = h;
        int t = h >> 7;
        U w = h ^ (h << 24);
        h = h * 31 + low(&s) + middle(&t) + upper(&w);
        h = h * 31 + change(a, a + (i & 1), h);
        h = h * 31 + boundary(&s) + shared(&s) + unaligned_field(a);
        U observed = observe(&s, t);
        h = h * 31 + observed + s;
    }
    printf("%lu\n", h);
}
