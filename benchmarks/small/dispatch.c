unsigned run(const unsigned char *, unsigned);

#ifndef DRIVER
#ifdef THREADED
#define OP(n) op##n
#define NEXT() goto *labels[*p++ & 7]
#else
#define OP(n) case n
#define NEXT() continue
#endif

unsigned run(const unsigned char *p, unsigned x) {
#ifdef THREADED
    static void *const labels[] = {
        &&op0, &&op1, &&op2, &&op3, &&op4, &&op5, &&op6, &&op7
    };
    NEXT();
    {
#elif defined(WHILE)
    while (1) switch (*p++ & 7) {
#else
    for (;;) switch (*p++ & 7) {
#endif
    OP(0): x += 7;       NEXT();
    OP(1): x ^= x >> 5;  NEXT();
    OP(2): x *= 9;       NEXT();
    OP(3): x ^= 123;     NEXT();
    OP(4): x = ~x;       NEXT();
    OP(5): x -= 3;       NEXT();
    OP(6): x ^= x << 3;  NEXT();
    OP(7): return x;
    }
}
#else
#include <stdio.h>

int main(void) {
    unsigned x = 3;
#ifdef MIXED
    unsigned char ops[4097];
    for (unsigned i = 0; i < 4096; ++i) {
        x = x * 1664525u + 1013904223u;
        ops[i] = (x >> 16) % 7;
    }
    ops[4096] = 7;
    const unsigned count = 1300;
#else
    const unsigned char ops[] = {0,1,2,0,3,4,2,5,6, 0,1,2,0,3,4,2,5,6, 7};
    const unsigned count = 2500000;
#endif
    for (unsigned i = 0; i < count; ++i) x = run(ops, x);
    printf("%u\n", x);
}
#endif
