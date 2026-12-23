/* A function that ends by calling another with more vectors than there are registers for: those that go
 * on the stack go there whole, whether it is called or, as the last thing done, jumped to. */
#include <stdio.h>
#define KEEP __attribute__((noinline))
typedef long L __attribute__((vector_size(16)));
typedef float F __attribute__((vector_size(16)));
#define TEN(T) T a, T b, T c, T d, T e, T f, T g, T h, T i, T j
KEEP long last(TEN(L)) { return a[1] + b[0] * 3 + h[1] * 5 + i[0] * 7 + i[1] * 11 + j[0] * 13 + j[1] * 17; }
KEEP long swapped(TEN(L)) { return last(a, b, c, d, e, f, g, h, j, i); }
KEEP long changed(TEN(L)) { return last(j, i, c, d, e, f, g, a, i + a, j ^ b); }
KEEP float lastf(TEN(F)) { return a[3] + i[0] * 2 + i[1] * 3 + i[2] * 5 + i[3] * 7 + j[0] * 11 + j[1] * 13 + j[2] * 17 + j[3] * 19; }
KEEP float swappedf(TEN(F)) { return lastf(a, b, c, d, e, f, g, h, j, i); }
KEEP double mixed(double a, L b, double c, L d, double e, L f, double g, L h, double i, L j, double k, L l)
{ return a + c + e + g + i * 3 + k * 5 + j[0] * 7. + j[1] * 11. + l[0] * 13. + l[1] * 17. + b[0] + d[1] + f[0] + h[1]; }
KEEP double through(double a, L b, double c, L d, double e, L f, double g, L h, double i, L j, double k, L l)
{ return mixed(c, d, a, b, g, h, e, f, k, l, i, j); }

int main(void)
{
    L v[10]; F w[10];
    for (int k = 0; k < 10; k++) {
        v[k] = (L){ (k + 1) * 10000000019L, (k + 1) * -30000000007L };
        w[k] = (F){ k + 1, k * 2 + 1, k * 3 + 2, k * 5 + 1 };
    }
#define ALL(V) V[0], V[1], V[2], V[3], V[4], V[5], V[6], V[7], V[8], V[9]
    printf("%ld %ld %ld\n", last(ALL(v)), swapped(ALL(v)), changed(ALL(v)));
    printf("%g %g\n", lastf(ALL(w)), swappedf(ALL(w)));
    printf("%.17g\n", through(1, v[0], 2, v[1], 3, v[2], 4, v[3], 5, v[4], 6, v[5]));
}
