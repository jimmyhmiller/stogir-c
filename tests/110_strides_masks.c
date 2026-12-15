extern int printf(const char *, ...);
#define KEEP static __attribute__((noinline))

#define ADDRESS(k) \
    KEEP unsigned long long offset_##k(unsigned long long base, unsigned long long i) \
    { return base + k * i + 17; }
ADDRESS(6)
ADDRESS(10)
ADDRESS(18)
ADDRESS(12)
ADDRESS(20)
ADDRESS(36)
ADDRESS(24)
ADDRESS(40)
ADDRESS(72)

KEEP unsigned long long table(const unsigned char *p, long i)
{
    return p[24 * i] + 13 * p[40 * i] + 31 * p[72 * i];
}

KEEP long long low(unsigned long long x, unsigned n)
{
    return (int)(x & ((1ULL << (n & 31)) - 1));
}

KEEP long long cross(unsigned long long x, unsigned n)
{
    return (int)(x & ((1ULL << (n & 63)) - 1));
}

KEEP unsigned long long word(unsigned x, unsigned y, unsigned z)
{
    return (unsigned long long)(3u * x) + (5u * y) + (9u * z) + (x << 3);
}

int main(void)
{
    unsigned char data[1024];
    for (int j = 0; j < 1024; ++j) data[j] = (unsigned char)(j * 67);
    unsigned long long h = 217;
    for (unsigned j = 0; j < 4096; ++j) {
        h += table(data + 512, (int)(j % 15) - 7);
        h ^= offset_6(h, ~h) + offset_10(j, h) + offset_18(h, j);
        h += offset_12(j, h) + offset_20(h, j) + offset_36(h, ~h);
        h ^= offset_24(j, h) + offset_40(h, j) + offset_72(h, ~h);
        h += low(h, j) + cross(h, j);
        h ^= word((unsigned)h, (unsigned)(h >> 31), (unsigned)~h);
    }
    printf("%llu\n", h);
}
