#include <stdio.h>
#include <string.h>

#define KEEP __attribute__((noinline))

typedef struct { float x, y, z, w; } four;

/* All of it may be read before any is written. */
KEEP void scaled(four *r, const four *a, const four *b, float k)
{
    float x = a->x + b->x * k, y = a->y + b->y * k, z = a->z + b->z * k, w = a->w + b->w * k;
    r->x = x; r->y = y; r->z = z; r->w = w;
}

/* What is written may be what is read next. */
KEEP void in_turn(int *r, const int *a)
{
    r[0] = a[0] * 3; r[1] = a[1] * 3; r[2] = a[2] * 3; r[3] = a[3] * 3;
}

KEEP void multiply(double *o, const double a[4][4], const double b[4][4])
{
    double r[16];
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++)
            r[4 * i + j] = a[i][0] * b[0][j] + a[i][1] * b[1][j] + a[i][2] * b[2][j] + a[i][3] * b[3][j];
    for (int n = 0; n < 16; n++) o[n] = r[n];
}

/* The operands the other way round in some, the last written first, and one unlike the others. */
KEEP void shuffled(unsigned *restrict r, const unsigned *a)
{
    r[3] = (a[3] ^ a[7]) << 3; r[1] = (a[5] ^ a[1]) << 3; r[0] = (a[0] ^ a[4]) << 3; r[2] = (a[6] ^ a[2]) << 3;
    r[4] = a[0] + 1; r[5] = a[1] + 2; r[6] = a[2] + 3; r[7] = a[3] - 4;
}

KEEP int bytes(signed char *restrict r, const signed char *a)
{
    int seen = a[2];
    for (int i = 0; i < 8; i++) r[i] = (signed char)(a[i] >> 1);
    return seen + a[3];
}

KEEP char *joined(char *d, const char *s) { memset(d, 0, 24); strcpy(d, s); return strcat(d, " and more"); }

int main(void)
{
    four f[3] = { { 1, 2, 3, 4 }, { .5f, -1, 8, 0 }, { 9, 9, 9, 9 } };
    scaled(&f[2], &f[0], &f[1], 2); scaled(&f[0], &f[0], &f[1], -1);
    scaled((four *)&f[0].y, &f[0], &f[1], 3);
    for (int i = 0; i < 3; i++) printf("%g %g %g %g\n", f[i].x, f[i].y, f[i].z, f[i].w);
    int n[12] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12 };
    in_turn(n + 1, n); in_turn(n + 6, n + 7);
    for (int i = 0; i < 12; i++) printf("%d ", n[i]);
    double a[4][4], b[4][4], o[16];
    for (int i = 0; i < 16; i++) { a[i / 4][i % 4] = i * 0.5 - 3; b[i / 4][i % 4] = 7 - i; }
    multiply(o, a, b); multiply(&a[0][0], a, b); multiply(&b[1][1] - 5, b, a);
    for (int i = 0; i < 16; i++) printf("%g %g %g ", o[i], a[i / 4][i % 4], b[i / 4][i % 4]);
    unsigned u[8], v[8] = { 1, 20, 300, 4000, 50000, 600000, 7000000, 80000000 };
    shuffled(u, v);
    for (int i = 0; i < 8; i++) printf("%u ", u[i]);
    signed char c[8], d[8] = { -128, 127, -1, 0, 5, -5, 64, 3 };
    printf("%d ", bytes(c, d));
    for (int i = 0; i < 8; i++) printf("%d ", c[i]);
    char t[64];
    puts(joined(t, "this"));
    return 0;
}
