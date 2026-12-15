// Only a complete XOR reduction of the low byte gives its parity.
extern int printf(const char *, ...);
#define KEEP static __attribute__((noinline))
typedef unsigned long U;

KEEP U ascending(U x)
{
    x ^= x >> 1;
    x ^= x >> 2;
    x ^= x >> 4;
    return x & 1;
}

KEEP unsigned descending(unsigned x)
{
    x ^= x >> 4;
    x ^= x >> 2;
    x ^= x >> 1;
    return x & 1;
}

KEEP U shared(U x)
{
    U a = x ^ (x >> 1);
    U b = a ^ (a >> 2);
    return a * 17 + b * 9 + ((b ^ (b >> 4)) & 1);
}

KEEP U changed(U x, U y)
{
    U a = x ^ (x >> 1);
    U b = a ^ (y >> 2);
    return (b ^ (b >> 4)) & 1;
}

KEEP U different_shift(U x)
{
    x ^= x >> 1;
    x ^= x >> 2;
    x ^= x >> 3;
    return x & 1;
}

KEEP U two_bits(U x)
{
    x ^= x >> 1;
    x ^= x >> 2;
    x ^= x >> 4;
    return x & 3;
}

int main(void)
{
    U h = 17;
    for (U i = 0; i < 1024; ++i) {
        U x = ((h << 8) | i) ^ (i << 32);
        unsigned parity = 0;
        for (int j = 0; j < 8; ++j) parity ^= (i >> j) & 1;
        if (ascending(x) != parity || descending((unsigned)x) != parity) return 1;
        h = h * 31 + shared(x) + 7 * changed(x, h) + 3 * different_shift(x) + two_bits(x);
    }
    printf("%lu\n", h);
}
