// Compile twice, once with -DCALLEE, using different compilers.
#include <stdarg.h>

typedef struct { float a, b, c; } triple;
typedef struct { long i, j, k; } big;
typedef struct { unsigned long a, b; } pair;
typedef unsigned __int128 wide;
typedef unsigned char octets __attribute__((vector_size(16)));
typedef struct { octets part[2]; } vectors;
typedef struct { long double a, b, c; } extended;
typedef long double _Complex cquad;
static const wide wide_value = ((wide)0x123456789abcdef0UL << 64) | 37;
_Static_assert(sizeof(va_list) == 32, "AAPCS64 va_list");
_Static_assert(__LDBL_MANT_DIG__ == 113, "binary128");

int probe(int tag, ...);
int overflow(int a, int b, int c, int d, int e, int f, int g, int h, char i,
             short j, int k, int l, double m, double n, double o, double p,
             double q, double r, double s, double t, float u, float v, triple w, ...);
int closed(int a, int b, int c, int d, int e, int f, int g, ...);
int aligned(int a, wide b, int c, ...);
int take_list(va_list ap);
vectors mix(vectors a, octets b, vectors c);
extended quad_args(extended x, cquad y, ...);
cquad divide(cquad x, cquad y);

#ifdef CALLEE
vectors mix(vectors a, octets b, vectors c)
{
    return (vectors){{a.part[1] + b, a.part[0] ^ c.part[1]}};
}

extended quad_args(extended x, cquad y, ...)
{
    va_list ap;
    va_start(ap, y);
    vectors a = va_arg(ap, vectors);
    // Two quad registers cannot fit in the one remaining vector register.
    cquad b = va_arg(ap, cquad);
    long double c = va_arg(ap, long double);
    va_end(ap);
    return (extended){x.a + a.part[1][5], x.b + __imag__ y + __real__ b, x.c + c};
}

cquad divide(cquad x, cquad y) { return x / y; }

int probe(int tag, ...)
{
    va_list ap, cp;
    va_start(ap, tag);
    va_copy(cp, ap);
    if (tag != 5 || take_list(cp) != 31 || va_arg(cp, int) != 31) return 1;
    if (va_arg(ap, int) != 31 || va_arg(ap, double) != 1.5) return 2;
    triple t = va_arg(ap, triple);
    if (t.a != 1.0f || t.b != 2.5f || t.c != 3.0f) return 3;
    if (va_arg(ap, wide) != wide_value) return 4;
    big b = va_arg(ap, big);
    if (b.i != 42 || b.j != 43 || b.k != 44) return 5;
    if (va_arg(ap, long) != 8) return 6;
    for (int i = 0; i < 14; i++) if (va_arg(ap, double) != i + 0.25) return 7;
    if (va_arg(ap, wide) != wide_value + 4) return 8;
    va_end(cp);
    va_end(ap);
    return 0;
}

int overflow(int a, int b, int c, int d, int e, int f, int g, int h, char i,
             short j, int k, int l, double m, double n, double o, double p,
             double q, double r, double s, double t, float u, float v, triple w, ...)
{
    va_list ap;
    va_start(ap, w);
    if (a != 1 || h != 8 || i != 9 || j != -42 || k != 11 || l != 12) return 11;
    if (m != 1 || t != 8 || u != 0.5f || v != 1.5f || w.a != 1 || w.b != 2 || w.c != 3) return 12;
    if (va_arg(ap, int) != 77 || va_arg(ap, wide) != wide_value) return 13;
    va_end(ap);
    return 0;
}

int closed(int a, int b, int c, int d, int e, int f, int g, ...)
{
    va_list ap;
    va_start(ap, g);
    pair p = va_arg(ap, pair);
    if (p.a != 42 || p.b != 43 || va_arg(ap, int) != 99) return 14;
    va_end(ap);
    return 0;
}

int aligned(int a, wide b, int c, ...)
{
    va_list ap;
    va_start(ap, c);
    if (a != 7 || b != wide_value || c != -77 || va_arg(ap, wide) != wide_value + 5) return 15;
    va_end(ap);
    return 0;
}
#else
int take_list(va_list ap) { return va_arg(ap, int); }

int main(void)
{
    vectors a = {{{1, 2, 3}, {4, 5, 6, 7, 8, 9}}};
    vectors b = mix(a, (octets){4, 3, 2}, a);
    if (b.part[0][0] != 8 || b.part[1][1] != 7 || b.part[1][5] != 9) return 16;
    cquad z = 6.0L + 2.0iL;
    extended e = quad_args((extended){3, 5, 7}, z, a, z, 1.25L);
    if (e.a != 12 || e.b != 13 || e.c != 8.25L) return 17;
    z = divide(z, 1.0L + 1.0iL);
    if (__real__ z != 4 || __imag__ z != -2 || __builtin_fabsl(-0x1p-3200L) != 0x1p-3200L) return 18;
    int r = probe(5, 31, 1.5, (triple){1, 2.5, 3}, wide_value,
                  (big){42, 43, 44}, 8L, 0.25, 1.25, 2.25, 3.25, 4.25, 5.25, 6.25,
                  7.25, 8.25, 9.25, 10.25, 11.25, 12.25, 13.25, wide_value + 4);
    if (r) return r;
    r = overflow(1, 2, 3, 4, 5, 6, 7, 8, 9, -42, 11, 12, 1, 2, 3, 4, 5,
                 6, 7, 8, 0.5, 1.5, (triple){1, 2, 3}, 77, wide_value);
    if (r) return r;
    r = closed(1, 2, 3, 4, 5, 6, 7, (pair){42, 43}, 99);
    if (r) return r;
    return aligned(7, wide_value, -77, wide_value + 5);
}
#endif
