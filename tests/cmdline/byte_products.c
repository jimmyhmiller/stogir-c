/* All pairs of byte factors, including the high bit of each operand.
   The driver uses scalar C from a separate translation unit. */
typedef unsigned char B;
typedef unsigned long N;

#ifndef DRIVER
void products(B *restrict d, const B *a, const B *b, N n) {
    for (N i = 0; i < n; ++i) d[i] = a[i] * b[i];
}

B product(const B *a, N n, B seed) {
    for (N i = 0; i < n; ++i) seed *= a[i];
    return seed;
}

B some(const B *a, const B *b, N n, B seed) {
    for (N i = 0; i < n; ++i) if (b[i] & 1) seed *= a[i];
    return seed;
}

unsigned wider(const B *a, N n, unsigned seed) {
    for (N i = 0; i < n; ++i) seed *= a[i];
    return seed;
}
#else
void products(B *, const B *, const B *, N);
B product(const B *, N, B);
B some(const B *, const B *, N, B);
unsigned wider(const B *, N, unsigned);

int main(void) {
    enum { len = 2 * 256 * 256 };
    static B a[len], b[len], d[len + 1];
    for (N i = 0; i < len; ++i) {
        a[i] = (i >> 1) ^ (i & 1 ? 255 : 0);
        b[i] = (i >> 9) ^ (i & 1 ? 127 : 0);
    }
    d[len] = 91;
    products(d, a, b, len);
    if (d[len] != 91) return 1;
    for (N i = 0; i < len; ++i) if (d[i] != (B)(a[i] * b[i])) return 2;

    /* Long runs of odd inputs avoid reducing to zero. Change just
       one even or odd lane to detect a lost factor or a wrong tail. */
    for (N i = 0; i < 521; ++i) {
        a[i] = 13 + 22 * i;
        b[i] = (i * 127 + i / 7) >> 2;
    }
    for (N n = 0; n <= 521; ++n) {
        B seed = 37 + 62 * n;
        B x = seed, y = seed;
        unsigned w = 0x9abc0000u + seed;
        for (N i = 0; i < n; ++i) {
            x *= a[i];
            if (b[i] & 1) y *= a[i];
            w *= a[i];
        }
        if (product(a, n, seed) != x || product(a, n, 2 * seed) != (B)(2 * x)) return 3;
        if (some(a, b, n, seed) != y) return 4;
        if (wider(a, n, 0x9abc0000u + seed) != w) return 5;
        if (n > 0) {
            N at = (n * 229 + n / 3) % n;
            B old = a[at];
            a[at] *= 2;
            if (product(a, n, seed) != (B)(2 * x)) return 6;
            a[at] = old;
        }
    }
    return 0;
}
#endif
