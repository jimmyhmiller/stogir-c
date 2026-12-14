void run(unsigned *dest, const unsigned *src, unsigned long n);

#ifndef DRIVER
void run(unsigned *dest, const unsigned *src, unsigned long n) {
    for (unsigned long i = 0; i < n; ++i) {
#ifdef SINGLE
        dest[i] = src[i] == 1;
#elif defined(BITWISE)
        dest[i] = (src[i] != 0) & (src[i] < 2);
#else
        dest[i] = src[i] != 0 && src[i] < 2;
#endif
    }
}
#else
#include <stdio.h>

int main(void) {
    unsigned src[4096], dest[4096];
    for (unsigned i = 0; i < 4096; ++i)
        src[i] = (i & 1) ? (i * 2654435761u) : (i >> 1) & 255;
    run(dest, src, 4096);
    for (unsigned i = 0; i < 4096; ++i)
        if (dest[i] != (src[i] == 1)) return 1;
    unsigned sum = 0;
    for (unsigned i = 0; i < 80000; ++i) {
        run(dest, src, 4096);
        sum += dest[(i * 13) & 4095];
    }
    printf("%u\n", sum);
}
#endif
