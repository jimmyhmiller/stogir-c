extern int printf(const char *, ...);
#define KEEP static __attribute__((noinline))
typedef unsigned char byte;

#define FOUR(p, z, k) do {           \
    (p)[z]         = (p)[z + k];     \
    (p)[z + k]     = (p)[z + 2 * k]; \
    (p)[z + 2 * k] = (p)[z + 3 * k]; \
    (p)[z + 3 * k] = (p)[z + 4 * k]; \
} while (0)

KEEP void back(byte *p, int z) { FOUR(p, z, -1); }
KEEP void front(byte *p, unsigned z) { FOUR(p, z, 1); }
KEEP void fixed(byte *p)
{
    FOUR(p, 0, 1);
    FOUR(p, 4, 1);
}
KEEP void pair(byte *p)
{
    p[0] = p[-1];
    p[-1] = p[-2];
}
KEEP void suffix(byte *p)
{
    FOUR(p, 0, -1);
    p[-4] = p[-5];
}
KEEP void long_shift(byte *p, unsigned z)
{
    FOUR(p, z, -1);
    FOUR(p, z - 4, -1);
}
KEEP void reversed(byte *p)
{
    p[0] = p[1];
    p[-1] = p[0]; // Must observe the previous store.
    p[-2] = p[-1];
    p[-3] = p[-2];
}
KEEP void observable(volatile byte *p, int z) { FOUR(p, z, 1); }

// Although three addresses are consecutive, the next source depends
// on a different index. It can even read a byte just overwritten.
KEEP void other_index(byte *p, unsigned z, unsigned w)
{
    p[z] = p[z + 1];
    p[z + 1] = p[z + 2];
    p[z + 2] = p[w + 3];
    p[w + 3] = p[w + 4];
}

KEEP void broken(byte *p, unsigned z, byte *q)
{
    p[z] = p[z + 1];
    p[z + 1] = p[z + 2];
    *q = 231; // May overlap.
    p[z + 2] = p[z + 3];
    p[z + 3] = p[z + 4];
}

int main(void)
{
    byte p[96];
    unsigned h = 1;
    for (unsigned i = 0; i < 64; ++i) {
        for (int j = 0; j < 96; ++j) p[j] = 17 * j + i;
        back(p + 44, (int)i - 32);
        front(p + 10, i);
        fixed(p + i);
        pair(p + i + 3);
        suffix(p + i + 7);
        long_shift(p, i + 8);
        reversed(p + i + 4);
        observable(p + i, 7);
        other_index(p, i + 3, i + i % 5);
        broken(p, i, p + i + i % 5);
        for (int j = 0; j < 96; ++j) h = h * 37 + p[j];
    }
    printf("%u\n", h);
}
