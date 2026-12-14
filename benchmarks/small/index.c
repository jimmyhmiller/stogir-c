int run(unsigned *dst, const unsigned *src, int n);

#ifndef DRIVER
int run(unsigned *dst, const unsigned *src, int n) {
#ifdef WIDE
    long i = 0;
#else
    int i = 0;
#endif
    do {
        dst[i] = src[i] ^ (unsigned)i;
        ++i;
    } while (i < n);
    return i;
}
#else
#include <stdio.h>

int main(void) {
    unsigned src[2048], dst[2048], hash = 0;
    for (unsigned j = 0; j < 2048; ++j)
        src[j] = j * 2654435761u;
    for (unsigned round = 0; round < 32768; ++round) {
        int n = run(dst, src, 2048 - (round & 31));
        hash = hash * 33 + dst[n - 1] + dst[round & 1023];
    }
    printf("%u\n", hash);
}
#endif
