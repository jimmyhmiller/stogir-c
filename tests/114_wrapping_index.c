// The middle of this mapping need not be backed by memory. Only the
// pages at its two ends are accessed. A byte shift across the boundary
// cannot use a single word load/store even if its indices look adjacent.
#define _GNU_SOURCE
#include <stdio.h>
#include <sys/mman.h>

typedef unsigned char byte;
#define SHIFT(name, type, step)                               \
    static __attribute__((noinline))                          \
    void name(byte *p, unsigned z)                            \
    {                                                         \
        p[(type)z] = p[(type)(z + step)];                     \
        p[(type)(z + step)] = p[(type)(z + 2 * step)];        \
        p[(type)(z + 2 * step)] = p[(type)(z + 3 * step)];    \
        p[(type)(z + 3 * step)] = p[(type)(z + 4 * step)];    \
    }

// Do all index arithmetic unsigned, then convert each result.
SHIFT(back_s, int, -1)
SHIFT(front_s, int, 1)
SHIFT(back_u, unsigned, -1)
SHIFT(front_u, unsigned, 1)

int main(void)
{
    const unsigned long span = 1UL << 32;
    byte *p = mmap(NULL, span, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (p == MAP_FAILED || mprotect(p, 65536, PROT_READ | PROT_WRITE) ||
        mprotect(p + span - 65536, 65536, PROT_READ | PROT_WRITE)) {
        perror("mapping wrapping index test");
        return 1;
    }

    unsigned h = 17;
    for (unsigned k = 0; k < 4; ++k) {
        for (int j = -12; j <= 12; ++j) {
            for (int i = -40; i < 40; ++i) p[(unsigned)i] = h + i * 19;
            switch (k) {
            case 0: back_s(p + span / 2, j + 0x80000000u); break;
            case 1: front_s(p + span / 2, j + 0x80000000u); break;
            case 2: back_u(p, j); break;
            case 3: front_u(p, j); break;
            }
            for (int i = -40; i < 40; ++i) h = h * 31 + p[(unsigned)i];
        }
    }
    printf("%u\n", h);
    return munmap(p, span);
}
