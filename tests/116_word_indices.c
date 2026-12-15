// Keep indices signed through a choice, the loop body, and each exit.
extern int printf(const char *, ...);
#define KEEP static __attribute__((noinline))
typedef unsigned char byte;

KEEP unsigned choose(const byte *p, unsigned x, int delta)
{
    int i = (int)(x - 1);
    if (i < 0) i += delta;
    return p[i];
}

KEEP long choose_word(int a, int b, int flag)
{
    return flag ? (long)a : (long)b;
}

KEEP long mixed(int a, unsigned b, int flag)
{
    return flag ? (long)a : (long)b;
}

// Two ways around the loop, one of which writes using the old index.
// The value sought need not be present. Return the index even on a miss.
KEEP long scan(byte *p, int i, int last, unsigned target)
{
    while (i <= last) {
        unsigned v = p[i];
        if (v == target) break;
        if (v & 1) {
            ++i;
            continue;
        }
        p[i] = v + 1;
        ++i;
    }
    return i;
}

KEEP long reverse(const byte *p, int i, int limit, int skip)
{
    long result = -123;
    while (i >= limit) {
        if (p[i] == 13) {
            result = i;
            break;
        }
        if (p[i] == 0) return 2L * i;
        if (p[i] != skip) result += p[i];
        --i;
    }
    return result;
}

int main(void)
{
    static const unsigned words[] = {0, 1, 0x7fffffff, 0x80000000, 0xfffffffe, ~0u};
    byte data[128], *p = data + 64;
    unsigned long h = 5;
    for (int i = 0; i < 6; ++i)
        for (int j = 0; j < 6; ++j)
            for (int k = 0; k < 2; ++k) {
                h = 31 * h + choose_word((int)words[i], (int)words[j], k);
                h = 31 * h + mixed((int)words[i], words[j], k);
            }
    for (int n = 0; n < 256; ++n) {
        for (int j = -64; j < 64; ++j) p[j] = (j * 7u + n) % 97;
        h = 31 * h + choose(p, n % 96 - 48, n % 43 - 12);
        h = 31 * h + reverse(p, n % 99 - 40, -38, n);
        h = 31 * h + scan(p, -55 + n % 98, 41, n % 101);
        h = 31 * h + reverse(p, 53, -61, n % 97);
        for (int j = -64; j < 64; ++j) h = 31 * h + p[j];
    }
    printf("%lu\n", h);
}
