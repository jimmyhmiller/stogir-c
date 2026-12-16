// Exercise both directions, unaligned groups, live loop results and
// subtrahends that would wrap if narrowed before the comparison.
extern int printf(const char *, ...);
#define KEEP static __attribute__((noinline))

KEEP unsigned short *down(unsigned short *p, unsigned n, unsigned amount)
{
    do {
        unsigned x = *--p;
        *p = (unsigned short)(x >= amount ? x - amount : 0);
    } while (--n);
    return p;
}

KEEP unsigned up(unsigned char *p, unsigned n, unsigned amount)
{
    unsigned x;
    do {
        x = *p;
        *p++ = (unsigned char)(x < amount ? 0 : x - amount);
    } while (--n);
    return x;
}

KEEP void before(unsigned short *p, unsigned long n, unsigned amount)
{
    do {
        unsigned x = *++p;
        *p = (unsigned short)(x > amount ? x - amount : 0);
    } while (--n);
}

KEEP void after(unsigned char *p, unsigned long n, unsigned amount)
{
    do {
        unsigned x = *p;
        *p-- = (unsigned char)(x <= amount ? 0 : x - amount);
    } while (--n);
}

KEEP void varying(unsigned short *p, unsigned n)
{
    do {
        unsigned x = *--p;
        *p = (unsigned short)(x >= n ? x - n : 0);
    } while (--n);
}

KEEP void ordered(volatile unsigned char *p, unsigned n, unsigned amount)
{
    do {
        unsigned x = *p;
        *p++ = (unsigned char)(x >= amount ? x - amount : 0);
    } while (--n);
}

// Fixed bounds exercise exact groups and single element tails. Keep
// the last value live, with untouched elements on either side.
KEEP unsigned positions(unsigned short *p)
{
    unsigned i, x;
    for (i = 3; i < 131; ++i) {
        x = p[i];
        p[i] = (unsigned short)(x >= 32768u ? x - 32768u : 0);
    }
    return (i << 16) | x;
}

KEEP unsigned pixels(unsigned char *p, unsigned amount)
{
    unsigned i, x;
    for (i = 0; i < 129; ++i) {
        x = p[i];
        p[i] = (unsigned char)(x < amount ? 0 : x - amount);
    }
    return x;
}

KEEP void mismatch(unsigned short *p)
{
    for (unsigned i = 0; i < 131; ++i) {
        unsigned x = p[i];
        p[i] = (unsigned short)(x >= 32768u ? x - 32767u : 0);
    }
}

KEEP void stride(unsigned short *p)
{
    for (unsigned i = 0; i < 81; ++i) {
        unsigned x = p[i * 2];
        p[i * 2] = (unsigned short)(x >= 7u ? x - 7u : 0);
    }
}

int main(void)
{
    static const unsigned amounts[] = {
        0, 1, 64, 127, 254, 255, 256, 257, 32768, 65534, 65535, 65536, ~0u
    };
    unsigned short words[211];
    unsigned char bytes[211];
    unsigned hash = 0;
    for (unsigned j = 0; j < sizeof amounts / sizeof amounts[0]; ++j) {
        unsigned amount = amounts[j];
        for (unsigned i = 0; i < 211; ++i) {
            words[i] = (unsigned short)(32767u + (i - 3) * (j + 1) * 1051);
            bytes[i] = (unsigned char)(i * 215 + amount);
        }
        words[19] = 32768;
        words[20] = 32769;
        hash += positions(words) + pixels(bytes + 1, amount);
        for (unsigned i = 0; i < 211; ++i)
            hash = hash * 131 + words[i] + (bytes[i] << 16);
        mismatch(words + 45);
        stride(words);
        for (unsigned i = 0; i < 211; ++i)
            hash = hash * 31 + words[i] + (bytes[i] << 16);
        for (unsigned n = 1; n <= 200; ++n) {
            for (unsigned i = 0; i < 211; ++i) {
                words[i] = (unsigned short)(~0u - 1697 * i + n);
                bytes[i] = (unsigned char)(n + 73 * i);
            }
            unsigned off = 1 + (n & 7);
            unsigned short *r = down(words + off + n, n, amount);
            hash += (unsigned)(r - words) + up(bytes + off, n, amount);
            for (unsigned i = 0; i < 211; ++i)
                hash = hash * 131 + words[i] + (bytes[i] << 16);
            before(words + off - 1, n, amount);
            after(bytes + off + n - 1, n, amount);
            varying(words + off + n, n);
            ordered(bytes + off, n, amount);
            for (unsigned i = 0; i < 211; ++i)
                hash = hash * 31 + words[i] + (bytes[i] << 16);
        }
    }
    printf("%u\n", hash);
}
