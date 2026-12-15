// The scaled index is unsigned arithmetic. Returning the actual
// sequence of word results catches a step taken at pointer width.
extern int printf(const char *, ...);
#define KEEP static __attribute__((noinline))
typedef unsigned long U;

KEEP U row(unsigned base, unsigned step, unsigned n)
{
    U h = 3;
    for (unsigned i = 0; i < n; ++i)
        h = h * 31 + (base + step*i);
    return h;
}

KEEP U rows(const short *a, unsigned width, unsigned n)
{
    U h = 5;
    for (unsigned j = 0; j < width; ++j)
        for (unsigned i = 0; i < n; ++i)
            h = h * 17 + a[width*i + j];
    return h;
}

KEEP U changing(unsigned base, unsigned step, unsigned n)
{
    U h = 7;
    for (unsigned i = 0; i < n; ++i) {
        h = h * 17 + (i * step + base);
        if (i & 1) ++step;
        else base += i;
    }
    return h;
}

KEEP U narrow(unsigned base, unsigned step, unsigned n)
{
    U h = 13;
    for (unsigned i = 0; i < n; ++i)
        h = h * 17 + ((i * step & 65535) + base);
    return h;
}

// The product is used only after leaving the loop.
KEEP U finish(const short *a, unsigned base, unsigned step, unsigned n)
{
    unsigned i = 0;
    while (i < n && a[i] >= 0) ++i;
    return base + step*i;
}

int main(void)
{
    short a[13 * 17];
    unsigned strides[] = {0, 1, 2, 17, 0x10001, 0x80000000, ~3U, ~0U};
    for (int i = 0; i < 13 * 17; ++i) a[i] = i * 429;
    U h = 13;
    for (unsigned j = 0; j < 8; ++j)
        for (unsigned n = 0; n <= 17; ++n) {
            unsigned base = n & 1 ? ~n : n;
            h = 31*h + row(base, strides[j], n);
            h = 31*h + rows(a, j + 6, n);
            h = 31*h + changing(base, strides[j], n);
            h = 31*h + narrow(base, strides[j], n);
            h = 31*h + finish(a, base, strides[j], n * 6);
        }
    printf("%lu\n", h);
}
