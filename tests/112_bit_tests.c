// Materialized tests and tests also used in control flow.
extern int printf(const char *, ...);
#define KEEP static __attribute__((noinline))
typedef unsigned long long u64;

KEEP unsigned flags(unsigned x, unsigned y)
{
    return ((x & 0x80000000) != 0) + 2 * ((x & 8) == 0)
        + 4 * ((y & 1) == 1) + 8 * ((y & 0x10000) != 0x10000);
}

KEEP u64 high(u64 x, int y)
{
    int shared = (x & 0x8000000000000000ULL) == 0;
    if (shared) y ^= 9;
    return shared + 3ULL * ((x & (1ULL << 42)) != 0)
        + 7ULL * ((y & (1ULL << 60)) == 0) + 101ULL * ((y & 24) == 8);
}

KEEP unsigned char small(unsigned x)
{
    return (x & 0x100u) == 0 || (x & 0x60000000u) == 0;
}

int main(void)
{
    u64 x = 11;
    for (unsigned j = 0; j < 65536; ++j) {
        x = x * 6364136223846793005ULL + 1;
        x += flags(x, x >> 32);
        x ^= high(x, (int)(x >> 13)) << (j & 63);
        x -= small(x);
    }
    printf("%llu\n", x);
}
