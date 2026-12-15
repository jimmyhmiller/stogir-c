// Testing a truncated difference against zero is only equivalent to
// comparing its inputs when the discarded bits cannot affect the test.
extern int printf(const char *, ...);
#define KEEP static __attribute__((noinline))
typedef unsigned long long u64;

KEEP unsigned classify(unsigned char a, unsigned char b)
{
    int d = (int)a - (int)b;
    if (d == 0) return 23;
    if (d > 0) return 31;
    return 7;
}

KEEP unsigned bounded(unsigned a, unsigned b)
{
    int d = (int)(a & 0x7fffffffu) - (int)(b & 0x7fffffffu);
    return (d < 0) + 2 * (d <= 0) + 4 * (d != 0) + 8 * (d >= 0);
}

KEEP unsigned wrapping(unsigned a, unsigned b)
{
    int d = (int)((u64)a - (u64)b);
    return (d == 0) + 2 * (d <= 0) + 4 * (d < 0) + 8 * (d > 0);
}

KEEP unsigned wider(u64 a, u64 b)
{
    int d = (int)(a - b);
    return (d != 0) + 2 * (d >= 0) + 4 * (d < 0);
}

int main(void)
{
    static const u64 values[] = {
        0, 1, 2, 255, 65535, 0x7fffffff, 0x80000000, 0x80000001, 0xffffffff,
        0x100000000ULL, 0x100000001ULL, 0x8000000000000000ULL, ~0ULL
    };
    unsigned h = 17;
    for (unsigned a = 0; a < 256; ++a)
        for (unsigned b = 0; b < 256; ++b)
            h = 37 * h + classify(a, b);
    for (unsigned i = 0; i < sizeof values / sizeof *values; ++i) {
        for (unsigned j = 0; j < sizeof values / sizeof *values; ++j) {
            u64 a = values[i], b = values[j];
            h = 37 * h + bounded(a, b);
            h = 37 * h + wrapping(a, b);
            h = 37 * h + wider(a, b);
        }
    }
    printf("%u\n", h);
}
