#include <stdio.h>

#define KEEP __attribute__((noinline))

typedef struct tree { int v; struct tree *l, *r; } tree;

static const signed char bits[16] = { 0, 1, 1, 2, 1, 2, 2, 3, 1, 2, 2, 3, 2, 3, 3, 4 };
static long told;

/* What is added is a parameter, read from memory after the call, or another call. */
KEEP long factorial(long n) { return n <= 1 ? 1 : n * factorial(n - 1); }
KEEP int count(unsigned long x) { int c = bits[x & 15]; if ((x >>= 4) != 0) c += count(x); return c; }
KEEP int sum(const tree *t) { if (!t) return 0; int a = sum(t->l), b = sum(t->r); return a + b + t->v; }
KEEP int fib(int n) { return n < 2 ? 1 : fib(n - 2) + fib(n - 1); }

/* What the call writes is read after it, so it is no loop. */
KEEP long after(long n) { if (n < 1) return 0; told += n; long r = after(n - 1); return r + told; }

/* One way with more, one without, and one that is no sum. */
KEEP unsigned mixed(unsigned n, unsigned k)
{
    if (n < 3) return k;
    if (n & 1) return mixed(n - 1, k + 1);
    if (n & 2) return n * 7 + mixed(n / 2, k);
    return 100 - mixed(n - 3, k ^ 5);
}

/* Narrower than it is added up in, and not a number to be put in another order. */
KEEP short small(short n) { return n < 1 ? 30000 : (short)(n * 900 + small(n - 1)); }
KEEP double real(int n) { return n < 1 ? 0.1 : real(n - 1) + 1.0 / n; }

int main(void)
{
    tree t[7] = { { 1, t + 1, t + 2 }, { -20, t + 3, 0 }, { 300, t + 4, t + 5 }, { 4, 0, t + 6 }, { 5 }, { 60 }, { -7 } };
    for (int i = -1; i < 21; i++)
        printf("%ld %d %d %ld %u %d %.17g\n", factorial(i), count(i * 0x123456789abul), fib(i), after(i), mixed(i, 9), small(i), real(i));
    printf("%d %ld\n", sum(t), told);
    return 0;
}
