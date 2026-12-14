typedef unsigned long U;
U run(const unsigned char *p, U n);
#ifndef DRIVER
U run(const unsigned char *p, U n) {
    U s = 0;
    for (U i = 0; i < n; ++i, p += 4) {
#ifdef DIRECT
        s += p[0] | (unsigned)p[1]<<8 | (unsigned)p[2]<<16 | (unsigned)p[3]<<24;
#else
        unsigned a = p[0], b = p[1], c = p[2], d = p[3];
        s += a | b<<8 | c<<16 | d<<24;
#endif
    }
    return s;
}
#else
#include <stdio.h>
int main(void) {
    unsigned char data[4104];
    for (unsigned i = 0; i < 4104; ++i) data[i] = (i * 253u ^ (i >> 2)) & 255;
    U s = 0;
    for (unsigned i = 0; i < 50000; ++i) s += run(data + (i & 7), 1024 - (i & 31));
    printf("%lu\n", s);
}
#endif
