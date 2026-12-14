typedef unsigned char byte;
unsigned long run(const byte *p, const byte *end);
#ifndef DRIVER
unsigned long run(const byte *p, const byte *end) {
    unsigned long x = 0;
#ifdef TRUSTED
    while (p < end) x = 10 * x + (*p++ - '0');
#elif defined(LOCAL)
    while (p < end) {
        unsigned d = *p++ - '0';
        if (d > 9) break;
        x = 10 * x + d;
    }
#else
    while (p < end && (unsigned)(*p - '0') < 10)
        x = 10 * x + (*p++ - '0');
#endif
    return x;
}
#else
#include <stdio.h>
#if defined(SHORT)
#define LENGTH(k) (4 - (k) % 5u)
enum { WIDTH = 4, CALLS = 5500000 };
#elif defined(MEDIUM)
#define LENGTH(k) (64 - (k))
enum { WIDTH = 64, CALLS = 343750 };
#elif defined(LONG)
#define LENGTH(k) (1024 - (k))
enum { WIDTH = 1024, CALLS = 21484 };
#else
#define LENGTH(k) ((k) % 17u + 1)
enum { WIDTH = 24, CALLS = 2400000 };
#endif
int main(void) {
    byte data[32][WIDTH];
    for (unsigned i = 0; i < 32; ++i)
        for (unsigned j = 0; j < WIDTH; ++j)
            data[i][j] = '0' + (i * 7 + j * 17u) % 10u;
    unsigned long x = 0;
    for (unsigned i = 0; i < CALLS; ++i) {
        unsigned k = i & 31;
        x += run(data[k], data[k] + LENGTH(k));
    }
    printf("%lu\n", x);
}
#endif
