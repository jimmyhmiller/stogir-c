// One local accumulator. Change one input per call and feed the
// previous result into the next seed. N leaves a scalar tail.
typedef unsigned U;
typedef unsigned long long W;

#if defined(WIDE) || defined(EXTEND) || defined(TOTAL) || defined(SIGNED_WIDE)
typedef W Result;
#else
typedef U Result;
#endif

#if defined(BYTES) || defined(CONTRAST)
typedef unsigned char In;
#elif defined(UNSIGNED_HALF)
typedef unsigned short In;
#elif defined(SIGNED_HALF)
typedef short In;
#elif defined(SIGNED_WIDE)
typedef int In;
#elif defined(TOTAL)
typedef W In;
#else
typedef U In;
#endif

Result run(const In *a, const In *b, unsigned long n, Result sum);

#ifndef DRIVER
Result run(const In *a, const In *b, unsigned long n, Result sum)
{
    for (unsigned long i = 0; i < n; ++i) {
#if defined(CONTRAST)
        sum += a[i] > b[i] ? a[i] - b[i] : b[i] - a[i];
#elif defined(TOTAL) || defined(EXTEND)
        sum += a[i];
#elif defined(WIDE)
        sum += (W)a[i] * b[i];
#elif defined(SIGNED_WIDE)
        sum += (long long)a[i] * b[i];
#elif defined(UNSIGNED_HALF)
        sum += (U)a[i] * b[i];
#else
        sum += a[i] * b[i];
#endif
    }
    return sum;
}
#else
#include <stdio.h>

static In sample(U seed)
{
#if defined(SIGNED_HALF)
    return (int)(seed >> 16) - 32768;
#elif defined(SIGNED_WIDE)
    return (int)(seed >> 1) - 1073741824;
#elif defined(TOTAL)
    return ((W)seed << 32) | (seed * 277803737u);
#else
    return seed;
#endif
}

int main(void)
{
    enum { N = 1021, COUNT = 262144 };
    static In a[N], b[N];
    U seed = 53;
    Result h = 11;
    for (U i = 0; i < N; ++i) {
        seed = seed * 1664525u + 1013904223u;
        a[i] = sample(seed);
        seed = seed * 1664525u + 1013904223u;
        b[i] = sample(seed);
    }
    for (U i = 0; i < COUNT; ++i) {
        a[i % N] = sample((U)h);
        h = run(a, b, N, h) * 31 + 5;
    }
    printf("%llu\n", (W)h);
    return 0;
}
#endif
