/* A short dot product fits a word. The sum of those words must be
   widened before it wraps, even with several independent accumulators. */
#include <stdio.h>

typedef unsigned char U;
typedef signed char S;
typedef unsigned long long W;
typedef unsigned short H;
typedef signed short I;
typedef unsigned int D;
typedef signed int J;
#define N ((1u << 23) + 131)
static U a[N], b[N];

#define DOT(A, B) \
__attribute__((noinline)) W product_##A##B(const A *x, const B *y, W n, W sum) { \
    for (W i = 0; i < n; ++i) sum += (W)x[i] * (W)y[i]; \
    return sum; \
}

DOT(U, U)
DOT(U, S)
DOT(S, U)
DOT(S, S)
DOT(H, H)
DOT(I, I)
DOT(D, D)
DOT(J, J)
DOT(D, J)
DOT(J, D)

int main(void) {
    W start = ~(W)53;
    for (unsigned i = 0; i < N; ++i) {
        a[i] = 255;
        b[i] = 128;
    }
    if (product_UU(a, a, N, start) != start + (W)N * 255 * 255) return 1;
    if (product_US(a, (S *)b, N, start) != start - (W)N * 255 * 128) return 2;
    if (product_SU((S *)b, a, N, start) != start - (W)N * 255 * 128) return 3;
    if (product_SS((S *)b, (S *)b, N, start) != start + (W)N * 128 * 128) return 4;
    for (unsigned i = 0; i < 65536; ++i) {
        a[i] = i >> 8;
        b[i] = i;
    }
    for (unsigned n = 0; n <= 258; ++n) {
        W m = n == 258 ? 65536 : n * 255;
        printf("%llx %llx %llx %llx\n", product_UU(a, b, m, start),
               product_US(a, (S *)b, m, start), product_SU((S *)a, b, m, start),
               product_SS((S *)a, (S *)b, m, start));
    }
    H h[521];
    D d[521];
    for (unsigned i = 0; i < 521; ++i) {
        h[i] = (H)(i * 27183u + 0x8000);
        d[i] = i * 27943891u + 0x80000000u;
    }
    for (unsigned n = 0; n <= 520; ++n) {
        printf("%llx %llx %llx %llx %llx %llx\n",
               product_HH(h, h+1, n, start), product_II((I *)h, (I *)h+1, n, start),
               product_DD(d, d+1, n, start), product_JJ((J *)d, (J *)d+1, n, start),
               product_DJ(d, (J *)d+1, n, start), product_JD((J *)d, d+1, n, start));
    }
    return 0;
}
