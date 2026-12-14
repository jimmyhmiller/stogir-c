// Byte reads through locals, including unaligned words in both byte orders.
typedef unsigned char byte;
typedef unsigned long long wide;
#define KEEP __attribute__((noinline))

KEEP unsigned short be16(const byte *p) {
    unsigned a = p[0], b = p[1];
    return (unsigned short)(b | (a << 8));
}

KEEP unsigned le32(const byte *p) {
    unsigned a = p[0], b = p[1], c = p[2], d = p[3];
    return a | (b << 8) | (c << 16) | (d << 24);
}

KEEP wide be64(const byte *p) {
    wide a = p[0], b = p[1], c = p[2], d = p[3];
    wide e = p[4], f = p[5], g = p[6], h = p[7];
    return (a << 56) | (b << 48) | (c << 40) | (d << 32)
         | (e << 24) | (f << 16) | (g << 8) | h;
}

KEEP unsigned partial(const byte *p) {
    unsigned a = p[0], b = p[1];
    return ((a & 15) << 8) | (b << 16);
}

KEEP unsigned gap(const byte *p) {
    unsigned a = p[0], b = p[1], c = p[3], d = p[3];
    return a | (b << 8) | (c << 24) | (d << 24);
}

KEEP unsigned changed(byte *p, byte *q) {
    unsigned a = p[0];
    *q = 123;
    unsigned b = p[1];
    return a | (b << 8);
}

KEEP wide sum(const byte *p, unsigned long n, wide start) {
    for (unsigned long i = 0; i < n; ++i, p += 4) {
        unsigned a = p[0], b = p[1], c = p[2], d = p[3];
        start += a | (b << 8) | (c << 16) | (d << 24);
    }
    return start;
}

KEEP wide to_end(const byte *p, const byte *end, wide start) {
    while (p < end) {
        unsigned a = p[0], b = p[1], c = p[2], d = p[3];
        start += a | (b << 8) | (c << 16) | (d << 24);
        p += 4;
    }
    return start;
}

KEEP wide countdown(const unsigned *p, unsigned long n, wide start) {
    while (n--) start += *p++;
    return start;
}

KEEP wide interval(const unsigned *p, unsigned long i, unsigned long end, wide start) {
    for (; i < end; ++i, ++p) start += *p;
    return start;
}

int main(void) {
    byte buf[272];
    for (unsigned i = 0; i < sizeof buf; ++i)
        buf[i] = (byte)(0xd3 + i * 39 + (i >> 2));
    if (sum((const byte *)0, 0, 19) != 19) return 1;
    if (countdown((const unsigned *)0, 0, 19) != 19) return 10;
    if (interval((const unsigned *)0, 12, 7, 19) != 19) return 11;
    if (to_end(buf + 1, buf, 19) != 19) return 12;
    for (unsigned k = 0; k < 16; ++k) {
        const byte *p = buf + k;
        unsigned words[64];
        if (be16(p) != p[0] * 256 + p[1]) return 2;
        if (partial(p) != (p[0] % 16) * 256u + p[1] * 65536u) return 3;
        if (gap(p) != p[0] + p[1] * 256u + p[3] * 16777216u) return 4;
        wide big = 0;
        for (int i = 0; i < 8; ++i) big = big * 256 + p[i];
        if (be64(p) != big) return 5;
        wide start = ~0ULL - 17, total = start;
        for (unsigned long n = 1; n <= 64; ++n) {
            const byte *q = p + 4 * (n - 1);
            unsigned x = 0;
            for (int i = 3; i >= 0; --i) x = x * 256 + q[i];
            if (le32(q) != x) return 6;
            total += x;
            if (sum(p, n, start) != total) return 7;
            // The limit can fall anywhere inside the last four-byte step.
            for (int j = 1; j <= 4; ++j)
                if (to_end(p, q + j, start) != total) return 13;
            words[n - 1] = x;
            if (countdown(words, n, start) != total) return 14;
            if (interval(words, ~0UL - n, ~0UL, start) != total) return 15;
        }
    }
    if (changed(buf, buf + 1) != 0x7bd3) return 8;
    if (changed(buf, buf) != 0x7bd3) return 9;
    return 0;
}
