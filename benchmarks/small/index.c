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

#if defined(TINY)
#define LENGTH(k) (1 + ((k) & 15))
enum { rounds = 1048576, mask = 0 };
#elif defined(SHORT)
#define LENGTH(k) (17 + ((k) & 31))
enum { rounds = 786432, mask = 15 };
#elif defined(EXACT)
#define LENGTH(k) 32
enum { rounds = 1048576, mask = 31 };
#else
#define LENGTH(k) (2048 - ((k) & 31))
enum { rounds = 32768, mask = 1023 };
#endif

int main(void) {
    unsigned src[2048], dst[2048], hash = 0;
    for (unsigned j = 0; j < 2048; ++j)
        src[j] = j * 2654435761u;
    for (unsigned round = 0; round < rounds; ++round) {
        int n = run(dst, src, LENGTH(round));
        hash = hash * 33 + dst[n - 1] + dst[round & mask];
    }
    printf("%u\n", hash);
}
#endif
