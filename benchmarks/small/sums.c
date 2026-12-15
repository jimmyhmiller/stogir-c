// A caller-visible accumulator may alias any element, even midstream.
// Compile the caller separately and exercise both disjoint and overlapping inputs.
typedef unsigned U;
#ifdef HALF
typedef short In;
#else
typedef U In;
#endif

void run(U *d, const In *a, const In *b, int n);

#ifndef DRIVER
void run(U *d, const In *a, const In *b, int n)
{
    for (int i = 0; i < n; ++i) {
#ifdef SUM
        *d += a[i];
#else
        *d += a[i] * b[i];
#endif
    }
}
#else
#include <stdio.h>

int main(void)
{
    enum { N = 1021, COUNT = 65536 };
    static In a[N], b[N];
#ifdef OVERLAP
    U *d = a + N/2;
#else
    U word = 37, *d = &word;
#endif
    U seed = 53, hash = 11;
    for (int i = 0; i < N; ++i) {
        seed = seed * 1664525u + 1013904223u;
        a[i] = (int)(seed >> 16) - 32768;
        seed = seed * 1664525u + 1013904223u;
        b[i] = (int)(seed >> 16) - 32768;
    }
    for (int i = 0; i < COUNT; ++i) {
        a[i % N] = (int)(hash >> 16) - 32768;
        run(d, a, b, N);
        hash = hash * 31 + *d;
    }
    printf("%u\n", hash);
    return 0;
}
#endif
