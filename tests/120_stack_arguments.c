// Conditional uses of parameters beyond the integer and floating
// argument registers. In particular a sibling call reuses these slots.
extern int printf(const char *, ...);
#define KEEP static __attribute__((noinline))
typedef unsigned long U;

KEEP U mix(U a, U b, U c, U d, U e, U f, U g, U h, U i, U j)
{
    return a + 3*b + 5*c + 7*d + 11*e + 13*f + 17*g + 19*h + 23*i + 29*j;
}

KEEP U permute(U a, U b, U c, U d, U e, U f, U g, U h, U i, U j)
{
    if (a & 1) return b + c;
    if (a & 2) return mix(a, b, c, d, e, f, h, g, j, i);
    return mix(a, b, c, d, e, f, i, j, g, h);
}

KEEP U narrow(U a, U b, U c, U d, U e, U f, U g, U h,
              signed char x, unsigned short y, int z, U mask)
{
    if (a & 8) return c + e;
    U r = mix(a, b, c, d, e, f, g, h, b, c);
    if (a & 4) return r + x;
    if (a & 2) return r + y;
    return r + ((a & 1) ? (U)z : mask);
}

KEEP U loop(U a, U b, U c, U d, U e, U f, U g, U h, U k, U other)
{
    if (a & 1) return f + g;
    volatile U data[1 + a % 17];
    U r = b ^ c;
    for (U i = 0; i < 1 + a % 17; ++i) {
        data[i] = mix(i, b, c, d, e, f, g, h, a, r);
        if (data[i] & 1) r = r * k + data[i];
        else r += other;
    }
    return r;
}

KEEP double floats(int flag, double a, double b, double c, double d,
                   double e, double f, double g, double h, double x, double y)
{
    if (flag & 1) return a + h;
    if (flag & 2) return c + x * f;
    return b - d + e + g * y;
}

// Keep more values across a call than can fit in preserved registers.
// Reassign one argument on a single path. Its new definition must not
// be reloaded from the original argument slot.
KEEP U pressure(U a, U b, U c, U d, U e, U f, U g, U h, U i, U j, U k, U l,
                U m, U n, U o, U p, unsigned char q, unsigned short r)
{
    U t = mix(q, a, b, i, c, d, k, n, j, r);
    if (a & 1) j = t;
    U u = mix(k, j, g, m, t, i, b, e, a, c);
    return u + mix(p, o, n, m, l, k, j, i, h, g) + d + f + q + r;
}

KEEP double many_floats(double a, double b, double c, double d, double e,
                        double f, double g, double h, double i, float j, double k)
{
    double t = floats((int)a, k, i, j, e, f, g, h, d, c, b);
    return t + 3*i + 5*j + 7*k;
}

int main(void)
{
    U h = 13;
    for (int i = 0; i < 192; ++i) {
        h = h * 31 + permute(i, 2, 3, 4, 5, 6, 7, 8, h, ~h);
        h = h * 31 + narrow(i, 3, 4, 5, 6, 7, 8, 9, i - 96, 65530 - i, i - 500, h);
        h = h * 31 + loop(i, 4, 5, 6, 7, 8, 9, 10, h, ~h);
        h = h * 31 + (long)floats(i, 1, 2, 3, 4, 5, 6, 7, 8, i + 0.5, 12.5 - i);
        h = h * 31 + pressure(i, 2, 3, 4, 5, 6, 7, 8, h, ~h, 11, 12, 13, 14, 15, 16, i, 65000 + i);
        h = h * 31 + (long)many_floats(i, 2, 3, 4, 5, 6, 7, 8, i + 0.25, i - 17.5f, i * 0.5);
    }
    printf("%lu\n", h);
}
