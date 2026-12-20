// Loops that take one bit away each round, and single bits set, cleared and turned.
#include <stdio.h>
#define F __attribute__((noinline))
F int p1(unsigned long x) {
    int n = 0;
    if (x) do
            n++;
        while (0 != (x = x & (x - 1)));
    return n;
}
F int p2(unsigned x) {
    int n = 0;
    while (x) {
        n++;
        x &= x - 1;
    }
    return n;
}
F long p3(unsigned long x, long n) {
    while (x) {
        n += 3;
        x &= x - 1;
    }
    return n + x;
}
F int p4(unsigned x) {
    int n = 0;
    while (x) {
        n++;
        x >>= 1;
    }
    return n;
}
F int p5(unsigned long x) {
    int n = 0;
    do {
        n++;
        x >>= 1;
    } while (x);
    return n;
}
F int p6(unsigned long x) {
    int n = 0;
    do {
        n += 2;
        x &= x - 1;
    } while (x);
    return n;
}
F int p7(unsigned char x) {
    int n = 0;
    while (x) {
        n++;
        x >>= 1;
    }
    return n;
}
F int p8(unsigned x, int *q) {
    int n = 0;
    while (x) {
        n += q[0];
        x &= x - 1;
    }
    return n;
}
F long p9(unsigned long x) {
    long n = 0, l = 0;
    while (x) {
        l = x;
        n++;
        x &= x - 1;
    }
    return n + l;
}
int bits(void);
int main() {
    bits();
    unsigned long v[] = {0,          1,          2,          3,         0x80, 0xff,
                         0x7fffffff, 0x80000000, 0xffffffff, 1ul << 63, ~0ul, 0x123456789abcdef};
    int q = 5;
    for (int i = 0; i < 12; i++)
        printf("%d %d %ld %d %d %d %d %d %ld\n", p1(v[i]), p2(v[i]), p3(v[i], 7), p4(v[i]), p5(v[i]),
               p6(v[i]), p7(v[i]), p8(v[i], &q), p9(v[i]));
}
typedef unsigned long u;
typedef unsigned w;
F u a1(u x, int k) { return x | 1ul << k; }
F u a2(u x, int k) { return x ^ 1ul << k; }
F u a3(u x, int k) { return x & ~(1ul << k); }
F w b1(w x, int k) { return x | 1u << (k & 31); }
F w b2(w x, int k) { return x ^ 1u << (k & 31); }
F w b3(w x, int k) { return x & ~(1u << (k & 31)); }
F u c1(u x, int k) { return x | 1u << (k & 31); }
F u c2(u x, u k) { return x & ~(u)(1u << (k & 31)); }
F int kept(u x, int k) { return (x | 1ul << k) == x; }
F u e(u *p, int n, int m) {
    u t = 0;
    for (int i = 0; i < n; i++) {
        p[i & 3] |= 1ul << (i * m & 63);
        t ^= 1ul << (p[i & 3] & 63);
    }
    return t;
}
F u g(u k) { return k | 1ul << k; }
int bits(void) {
    u h = 0;
    for (u i = 0; i < 70; i++) {
        u x = 0x123456789abcdeful * (i * 2 + 1);
        int k = i * 7 & 63;
        h = h * 31 + a1(x, k);
        h = h * 31 + a2(x, k);
        h = h * 31 + a3(x, k);
        h = h * 31 + b1(x, k);
        h = h * 31 + b2(x, k);
        h = h * 31 + b3(x, k);
        h = h * 31 + c1(x, k);
        h = h * 31 + c2(x, k);
        h = h * 31 + kept(x, k) + g(i & 63);
    }
    u p[4] = {1, 2, 3, 4};
    h = h * 31 + e(p, 100, 7) + p[0] + p[3];
    return printf("%lx\n", h);
}
