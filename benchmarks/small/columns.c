typedef unsigned short Tag;
typedef unsigned U;
typedef unsigned long W;
W run(const U *ids, const Tag *a, const Tag *b, const Tag *c, const Tag *d, U n);
#ifndef DRIVER
W run(const U *ids, const Tag *a, const Tag *b, const Tag *c, const Tag *d, U n) {
    W s = 0;
    while (n--) {
        U k = *ids++;
#ifdef SKIP
        if (!a[k]) continue;
#endif
#ifdef ONE
        s += 4 * a[k];
#else
        s += a[k] + b[k] + c[k] + d[k];
#endif
    }
    return s;
}
#else
#include <stdio.h>
int main(void) {
    static U ids[4096];
    static Tag a[1024], b[1024], c[1024], d[1024];
    U seed = 1234567;
    for (U i = 0; i < 4096; ++i) {
        seed = seed * 1664525u + 1013904223u;
        ids[i] = seed >> 22;
    }
    for (U i = 0; i < 1024; ++i) {
        if (i % 4) continue;
        U v = 1 + (i * 47u) % 7001;
        a[i] = v;
        b[i] = v / 2;
        c[i] = v * 2;
        d[i] = v - b[i];
    }
    W result = 0;
    for (U i = 0; i < 4096; ++i)
        result += run(ids, a, b, c, d, 4096);
    printf("%lu\n", result);
}
#endif
