// Rectangular reductions across independent outputs, plus the two
// scalar fallback cases. Build the driver separately so the compiler
// of the kernel sees neither the dimensions nor the relative addresses.
typedef unsigned U;
#if defined(DOUBLE)
typedef double In;
typedef double Out;
#elif defined(HALF)
typedef short In;
typedef U Out;
#else
typedef U In;
typedef U Out;
#endif

void run(Out *c, const In *a, const In *b, int m, int n, int depth);

#ifndef DRIVER
void run(Out *c, const In *a, const In *b, int m, int n, int depth)
{
    for (int i = 0; i < m; ++i) {
        for (int j = 0; j < n; ++j) {
#if defined(LOCAL)
            Out sum = 0;
            for (int k = 0; k < depth; ++k)
                sum += a[i*depth+k] * b[k*n+j];
            c[i*n+j] = sum;
#else
#ifndef UPDATE
            c[i*n+j] = 0;
#endif
            for (int k = 0; k < depth; ++k)
                c[i*n+j] += a[i*depth+k] * b[k*n+j];
#endif
        }
    }
}
#else
#include <stdio.h>

int main(void)
{
#ifdef SKINNY
    enum { M = 47, N = 5, K = 53, COUNT = 4800 };
#else
    enum { M = 47, N = 67, K = 53, COUNT = 360 };
#endif
    static In a[M*K], b[K*N];
#ifdef OVERLAP
    // K > M leaves room for a one-word displacement.
    Out *c = b + 1;
#else
    static Out c[M*N];
#endif
    U seed = 42, hash = 1;
    for (int i = 0; i < M*K; ++i) {
        seed = seed * 1664525u + 1013904223u;
        a[i] = (int)(seed >> 24) - 128;
    }
    for (int i = 0; i < K*N; ++i) {
        seed = seed * 1664525u + 1013904223u;
        b[i] = (int)(seed >> 24) - 128;
    }
    for (int i = 0; i < COUNT; ++i) {
        a[i % (M*K)] = (int)(hash & 255u) - 128;
        run(c, a, b, M, N, K);
        hash = 31u * hash + (U)(long long)c[i % (M*N)];
    }
    for (int i = 0; i < M*N; ++i) hash = 31u * hash + (U)(long long)c[i];
    printf("%u\n", hash);
    return 0;
}
#endif
