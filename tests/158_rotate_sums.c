// Term order may change only inside private additions of the same
// width. Keep an intermediate sum live across a rotate and observe a
// second copy of a word through a full-width use.
extern int puts(const char *);
typedef unsigned long long U64;
#define KEEP __attribute__((noinline))
#define STEP(a,b,c,d,k,s) do { \
    unsigned t = (a) + ((d) ^ ((b) & ((c) ^ (d)))) + data[k] + (0x92397781u + (k)); \
    (a) = ((t << (s)) | (t >> (32 - (s)))) + (b); \
} while (0)

KEEP unsigned mix(unsigned a, unsigned b, unsigned c, unsigned d, const unsigned *data)
{
    STEP(a,b,c,d,0,3);
    STEP(d,a,b,c,1,13);
    STEP(c,d,a,b,2,17);
    STEP(b,c,d,a,3,29);
    return a ^ b ^ c ^ d;
}

KEEP unsigned reference(unsigned a, unsigned b, unsigned c, unsigned d, const volatile unsigned *data)
{
    int shifts[] = {3, 13, 17, 29};
    for (int i = 0; i < 4; i++) {
        volatile unsigned t = (b & c) | (~b & d);
        t = t + a;
        t = t + data[i];
        t = t + (0x92397781u + i);
        unsigned next = ((t << shifts[i]) | (t >> (32 - shifts[i]))) + b;
        a = d; d = c; c = b; b = next;
    }
    return a ^ b ^ c ^ d;
}

KEEP U64 keep(U64 x, U64 y, const U64 *p, U64 *part)
{
    U64 m = (x ^ (x >> 9)) + *p;
    *part = m;
    U64 v = y + (m + 0x23457891u);
    return (v >> 13) | (v << 51);
}

KEEP U64 widened(U64 x, U64 y)
{
    U64 low = (unsigned)(x + y);
    U64 diff = (low ^ y) + (x + y);
    return diff ^ (diff >> 37);
}

int main(void)
{
    unsigned w = 5;
    for (unsigned i = 0; i < 4000; ++i) {
        unsigned input[4];
        for (int j = 0; j < 4; ++j) {
            w = w * 1664525u + 1013904223u;
            input[j] = w;
        }
        if (mix(input[0], i, w, ~i, input) != reference(input[0], i, w, ~i, input))
            return 1;
        volatile U64 x = ((U64)input[0] << 32) | input[1];
        volatile U64 y = ((U64)input[2] << 32) | input[3];
        U64 p = x * y + 1, part;
        U64 got = keep(x, y, &p, &part);
        volatile U64 u = (x ^ (x >> 9)) + p;
        if (part != u) return 2;
        volatile U64 total = u + y + 0x23457891u;
        if (got != ((total >> 13) | (total << 51))) return 3;
        volatile unsigned lo = (unsigned)(x + y);
        volatile U64 d = (lo ^ y) + (x + y);
        if (widened(x, y) != (d ^ (d >> 37))) return 4;
    }
    puts("ok");
    return 0;
}
