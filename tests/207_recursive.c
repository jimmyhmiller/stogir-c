/* Exercise linear history, then one, two and three remaining self calls.
   Unsigned arithmetic keeps both the recursion and the reference defined. */
#include <stdio.h>

unsigned history(unsigned n) {
    if (n < 4) return n;
    return (history(n - 1) * 9u + history(n - 4)) ^ history(n - 2);
}

unsigned nested(unsigned n, unsigned x) {
    if (!n) return x + 1;
    return nested(n - 1, x ? nested(n, x - 1) : 1);
}

static double branches(double x) {
    if (x <= 1.0) return 1.5;
    return branches(x - 1.5) - 0.5 * branches(x - 2.0);
}

int rotate(int a, int b, int c) {
    if (a <= b) return c;
    return rotate(rotate(a - 1, b, c), rotate(b - 1, c, a), rotate(c - 1, a, b));
}

volatile unsigned visits;
unsigned writes(unsigned n) {
    ++visits;
    if (n < 2) return 3;
    return writes(n - 1) ^ writes(n - 2);
}

__attribute__((noinline)) unsigned apart(unsigned n, unsigned y) {
    if (!n) return y;
    return apart(n - 1, y + n) - apart(n - 1, y ^ n);
}

__attribute__((weak)) unsigned replaceable(unsigned n, unsigned y) {
    if (!n) return y;
    return replaceable(n - 1, y | n) ^ replaceable(n - 1, y + n);
}

int main(void) {
    for (unsigned i = 0; i <= 15; ++i) {
        visits = 0;
        unsigned value = writes(i);
        printf("%u %u %.12a %d %u %u %u %u\n", history(i), nested(2, i), branches(i),
               rotate(i, i / 2, 0), value, visits, apart(i, 17), replaceable(i, 11));
    }
    return 0;
}
