unsigned run(const unsigned *p, unsigned long n, unsigned x);

#ifndef DRIVER
unsigned run(const unsigned *p, unsigned long n, unsigned x) {
#ifdef LAST
    /* Two 22-bit shifts erase every bit of a 32-bit word. */
    if (n > 2) { p += n - 2; n = 2; }
#endif
    for (unsigned long i = 0; i < n; ++i)
        x = (x << 22) + p[i];
    return x;
}
#else
#include <stdio.h>

int main(void) {
    unsigned p[1024], x = 1;
    for (unsigned i = 0; i < 1024; ++i) p[i] = (i ^ 511) * 65537u;
    unsigned check = x;
    for (unsigned i = 0; i <= 1024; ++i) {
        if (run(p, i, x) != check) return 1;
        if (i < 1024) check = (check << 22) + p[i];
    }
    for (unsigned i = 0; i < 1800000; ++i) x += run(p, (i & 1023) + 1, x);
    printf("%u\n", x);
}
#endif
