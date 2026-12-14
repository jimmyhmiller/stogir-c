#include <stddef.h>

#ifdef INDEPENDENT
#define OUT restrict
#else
#define OUT
#endif

void run(unsigned *OUT dst, const unsigned *x, const unsigned *y, size_t n);

#ifndef DRIVER
void run(unsigned *OUT dst, const unsigned *x, const unsigned *y, size_t n) {
    for (size_t i = 0; i < n; ++i)
        dst[i] = x[i] + y[i];
}
#else
#include <stdio.h>

#if defined(EIGHT)
#define LENGTH(k) 8
enum { rounds = 4194304 };
#elif defined(SHORT)
#define LENGTH(k) (1 + ((k) & 31))
enum { rounds = 1048576 };
#else
#define LENGTH(k) (1024 - ((k) & 31))
enum { rounds = 65536 };
#endif

int main(void) {
    unsigned x[1024], y[1024], dst[1024], hash = 0;
    for (unsigned i = 0; i < 1024; ++i) {
        x[i] = i * 2654435761u;
        y[i] = i * 31337u + 7;
    }
    for (unsigned k = 0; k < rounds; ++k) {
        size_t n = LENGTH(k);
        run(dst, x, y, n);
        hash = hash * 33 + dst[n - 1];
    }
    printf("%u\n", hash);
}
#endif
