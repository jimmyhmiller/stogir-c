// The caller varies the starting index on every call. The same kernel
// object must handle every length and both destination placements.
typedef unsigned U;
void run(U *out, const U *a, const U *b, int first, int end);

#ifndef DRIVER
void run(U *out, const U *a, const U *b, int first, int end)
{
    for (int i = first; i < end; ++i)
        *out += a[i] * b[i];
}
#else
#include <stdio.h>

int main(void)
{
    enum { N = TERMS + 16, COUNT = 67108864 / (TERMS + 8) };
    static U a[N], b[N];
    U seed = 53, h = 11;
#ifndef OVERLAP
    U sum = 37;
#endif
    for (int i = 0; i < N; ++i) {
        a[i] = seed = seed * 1664525u + 1013904223u;
        b[i] = seed = seed * 1664525u + 1013904223u;
    }
    for (int i = 0; i < COUNT; ++i) {
        int first = 1 + (i & 15);
#ifdef OVERLAP
        U *out = a + first + TERMS / 2;
#else
        U *out = &sum;
#endif
        a[first] = h;
        run(out, a, b, first, first + TERMS);
        h = h * 31 + *out;
    }
    for (int i = 0; i < N; ++i) h = h * 37 + a[i];
    printf("%u\n", h);
    return 0;
}
#endif
