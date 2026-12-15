// A signed shift can use unsigned extraction only inside the source.
// Also cover discontiguous masks, a shared shift and the top bit.
extern int printf(const char *, ...);
#define KEEP static __attribute__((noinline))
typedef unsigned long U;

KEEP U fields(long x)
{
    U a = (x >> 2) & 15;
    U b = (x >> 5) & 127;
    return a * b + ((x >> 56) & 255) + (((U)x >> 37) & 0xffff);
}

KEEP U boundary(int x)
{
    unsigned a = (x >> 25) & 255;
    unsigned b = (x >> 24) & 255;
    unsigned c = ((unsigned)x >> 25) & 255;
    return a + 257UL*b + 65537UL*c;
}

KEEP U sparse(U x)
{
    U t = x >> 7;
    return (t & 0xa5) + (t & 0x3ff) + ((x >> 9) & 0x255);
}

int main(void)
{
    U h = 13;
    for (unsigned i = 0; i < 4096; ++i) {
        U x = (i * 0x9e3779b97f4a7c15UL) ^ h;
        h = 31*h + fields((long)x) + boundary((int)x) + sparse(x);
    }
    printf("%lu\n", h);
}
