// The helper stays callable with arbitrary arguments. The driver sees
// only run(), with sizes and data unknown when the helper is compiled.
typedef unsigned U;
typedef unsigned long Index;

U run(const U *a, const U *b, Index n, U sum, U mode);

#ifndef DRIVER
#ifdef CALLBACK
typedef U (*Term)(U, U);
static U product(U x, U y) { return x * y; }

__attribute__((visibility("hidden")))
U reduce(const U *a, const U *b, Index n, U h, Term term, Index sa,
         Index sb, const U *weights)
{
    if (weights) {
        for (Index i = 0; i < n; ++i)
            h += term(a[sa * i], b[sb * i]) * weights[i];
    } else if (sa == 1 && sb == 1) {
        for (Index i = 0; i < n; ++i)
            h += term(a[i], b[i]);
    } else {
        for (Index i = 0; i < n; ++i)
            h += term(a[sa * i], b[sb * i]);
    }
    return h;
}
#else
__attribute__((visibility("hidden")))
U reduce(const U *a, const U *b, Index n, U h, U mode)
{
    for (Index i = 0; i < n; ++i) {
        U x = a[i], y = b[i], v;
        switch (mode) {
            case 0: v = x * y; break;
            case 1: v = x - y; break;
            case 2: v = x > y ? x - y : y - x; break;
            case 3: v = x & y; break;
            case 4: v = x | y; break;
            case 5: v = (x - y) * (x - y); break;
            default: v = x ^ y; break;
        }
        h += v;
    }
    return h;
}
#endif

U run(const U *a, const U *b, Index n, U sum, U mode)
{
#if defined(CALLBACK)
    return reduce(a, b, n, sum, product, 1, 1, 0);
#elif defined(MODE)
    return reduce(a, b, n, sum, 0);
#else
    return reduce(a, b, n, sum, mode);
#endif
}
#else
#include <stdio.h>

int main(void)
{
    enum { N = 1021, COUNT = 131072 };
    static U a[N], b[N];
    U h = 11, seed = 53;
    for (U i = 0; i < N; ++i) {
        a[i] = seed = seed * 1664525u + 1013904223u;
        b[i] = seed = seed * 1664525u + 1013904223u;
    }
    for (U i = 0; i < COUNT; ++i) {
        a[i % N] = h;
#ifdef MIXED
        h = run(a, b, N, h, i % 7) * 31 + 5;
#else
        h = run(a, b, N, h, 0) * 31 + 5;
#endif
    }
    printf("%u\n", h);
    return 0;
}
#endif
