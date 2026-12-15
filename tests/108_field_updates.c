extern int printf(const char *, ...);
#define KEEP static __attribute__((noinline))

typedef struct {
    unsigned len : 31;
    unsigned char wide : 1;
    unsigned hash : 30;
    unsigned char kind : 2;
} Header;

KEEP void init(Header *h, unsigned n, unsigned k)
{
    h->wide = 0;
    h->len = n;
    h->kind = k;
    h->hash = 0;
}

KEEP void change(Header *h, unsigned n)
{
    h->wide = n;
    h->len = n * 117;
    h->kind = 0;
    h->hash = n * 193;
}

// The byte supplies one mask in full. The others also use old bits.
KEEP unsigned set_high(unsigned *p, unsigned v)
{
    ((unsigned char *)p)[3] = (unsigned char)v;
    return *p & 0xf0000000u;
}
KEEP unsigned both(unsigned *p, unsigned v)
{
    ((unsigned char *)p)[1] = (unsigned char)v;
    return *p & 0x00ffff00u;
}
KEEP unsigned shared(unsigned *p, unsigned v)
{
    ((unsigned char *)p)[0] = (unsigned char)v;
    unsigned x = *p;
    return (x & 63) + (x >> 18);
}
KEEP unsigned ordered(volatile unsigned *p, unsigned v)
{
    ((volatile unsigned char *)p)[3] = (unsigned char)v;
    return *p & 0xff000000u;
}

int main(void)
{
    Header h = {0};
    unsigned x = 42, sum = 0;
    for (unsigned j = 0; j < 10000; ++j) {
        x = x * 1664525u + 1013904223u;
        init(&h, x, j);
        sum = 11 * sum + h.hash + h.len + h.wide + 53 * h.kind;
        change(&h, x);
        sum = 19 * sum + h.hash + h.len + h.wide + 113 * h.kind;
        unsigned a = x;
        sum += set_high(&a, j);
        sum += both(&a, j >> 4);
        sum += shared(&a, x >> 8);
        sum += ordered(&a, x >> 16);
        sum ^= a;
    }
    printf("%u\n", sum);
}
