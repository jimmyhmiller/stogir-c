// Several tests with one way out, this or that of one value, and a choice between a sum and not.
#include <stdio.h>
#define F __attribute__((noinline))
F int either(int x) {
    if (x == 4 || x == 6) return 1;
    return 0;
}
F int any_of(int x) { return x == 'a' || x == 'e' || x == 'i' || x == 'o' || x == 'u'; }
F int none_of(unsigned x) { return x != 8 && x != 9 && x != 24; }
F int way(int a, int b, int c) {
    if (a > 3 && b < 5 && c != 7) return a + b;
    return c;
}
F int ways(int a, int b, int c) {
    int r = 1;
    if (a > 3 || b < 5 || c == 7) r = a - b;
    return r * 3;
}
F long apart(long a, long *p) {
    if (p && *p > a && a > 0) return a;
    return p ? *p : -1;
}
F int flipped(int x, int c) { return c ? x : -x; }
F int nudged(int x, int c) { return c > 2 ? x + 1 : x; }
F int set_bit(unsigned x) { return (x & 64) ? 16 : 0; }
F int upper(int c) { return c >= 'a' && c <= 'z' ? c - 32 : c; }
int main(void) {
    for (int x = -3; x < 130; x++) {
        long v = x * 3;
        printf("%d%d%d %d %d %ld %ld %d %d %d %d\n", either(x), any_of(x), none_of(x),
               way(x & 7, x >> 3 & 7, x >> 1 & 7), ways(x & 7, x >> 3 & 7, x >> 1 & 7), apart(x, &v),
               apart(x, 0), flipped(x, x & 2), nudged(x, x & 3), set_bit(x), upper(x));
    }
}
