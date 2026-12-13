#include <stdio.h>
#if defined(__linux__) && defined(__x86_64__)
typedef __float128 quad;
// Check both ends of the 113-bit significand, including static folding.
static volatile quad tiny = 0x1p-16494Q;
static volatile quad almost = 1.0Q + 0x1p-112Q;
static volatile quad pi = 3.141592653589793238462643383279502884197169399Q;
static void show(quad x) {
    union { quad f; unsigned long long u[2]; } b = { .f = x };
    printf("%016llx %016llx\n", b.u[1], b.u[0]);
}
__attribute__((noinline)) static quad combine(quad x, float y, double z, int k) {
    return x*y + z - k;
}
int main(void) {
    volatile quad n = 0, inf = 1.0Q/n, nan = n/n;
    show(tiny); show(almost); show(pi); show(-n); show(inf);
    quad v = combine(pi, 3.5f, 2.0, 5);
    show(v); show(v/2.0Q); show(almost-1.0Q);
    printf("%d %d %d %d %d %d %d %d %d %d\n",
           nan == nan, nan != nan, nan < 0, nan <= 0, nan > 0, nan >= 0,
           n == 0, inf > v, !!tiny, !n);
    quad a = 0x1p90Q; a++; show(a); show(-a);
    printf("%d %u %lld %.17g %.8g\n",(int)v,(unsigned)pi,(long long)(v*-19),(double)v,(double)(float)v);
    printf("%.20Lg\n",(long double)pi);
    volatile long double f = 1.25L;
    show((quad)f);
    volatile unsigned long long m=0xffffffffffffffffULL;
    show((quad)m);
    return 0;
}
#else
int main(void) { return 0; }
#endif
