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
