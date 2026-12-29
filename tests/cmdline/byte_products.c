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

/* Exercise both halves of a word and both orientations of a product.
   The last field is copied, including when it is 255. */
void scaled(B *restrict d, const B *a, N n) {
    for (N i = 0; i < n; ++i) {
        unsigned scale = a[4*i+3];
        d[4*i] = (a[4*i] * scale + 127u) / 255u;
        d[4*i+1] = (scale * a[4*i+1] + 127u) / 255u;
        d[4*i+2] = (a[4*i+2] * scale + 127u) / 255u;
        d[4*i+3] = scale;
    }
}

void scaled_pair(B *restrict d, const B *a, N n) {
    for (N i = 0; i < n; ++i) {
        d[2*i] = a[2*i];
        d[2*i+1] = (a[2*i+1] * a[2*i] + 254) / 255;
    }
}
#else
void scaled(B *, const B *, N);
void scaled_pair(B *, const B *, N);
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

    for (N i = 0; i < len/4; ++i) {
        a[4*i] = i;
        a[4*i+1] = i ^ 85;
        a[4*i+2] = i ^ 170;
    }
    for (N start = 0; start < 2; ++start) {
        /* Every factor pair appears in each position, including when
           the multiplier has its high bit set. */
        for (N i = 0; i < len/4; ++i) a[4*i+3] = (i >> 8) + 128 * start;
        scaled(d, a, len/4);
        if (d[len] != 91) return 7;
        for (N i = 0; i < len; i += 4) {
            for (N j = 0; j < 3; ++j)
                if (d[i+j] != (a[i+j] * a[i+3] + 127) / 255) return 8;
            if (d[i+3] != a[i+3]) return 9;
        }
    }
    for (N i = 0; i < len/2; ++i) {
        a[2*i] = i;
        a[2*i+1] = i >> 8;
    }
    scaled_pair(d, a, len/2);
    if (d[len] != 91) return 10;
    for (N i = 0; i < len; i += 2)
        if (d[i] != a[i] || d[i+1] != (a[i+1] * a[i] + 254) / 255) return 11;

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
