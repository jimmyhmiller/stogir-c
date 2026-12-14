#include <stdint.h>
#include <stdio.h>

#define KEEP __attribute__((noinline))

struct tags { uint16_t *p; };

/* Repeated reads through an indexed pointer, with an early sentinel. */
KEEP int member(const struct tags *t, unsigned i, unsigned y) {
    if (!t->p[i]) return -1;
    if (t->p[i] == 1 || t->p[i] == 3 || t->p[i] == 4 || t->p[i] == 6 ||
        t->p[i] == 7 || t->p[i] == 9 || t->p[i] == 63)
        return 101 / (y | 1u);
    return 43 / (y | 1u);
}

KEEP unsigned dense(uint8_t x, unsigned y) {
    if (x != 255 && x != 252 && x != 253 && x != 254)
        return 100 / (y | 1u);
    return 2;
}

KEEP int shifted(uint64_t x) {
    if (x == 370 || x == 314 || x == 377 || x == 333 || x == 328)
        return 1;
    return 0;
}

KEEP int mixed(uint64_t x, uint64_t mask, unsigned n) {
    if ((mask >> (n & 63)) & 1) return (int)(x & 7);
    if (!(((uint32_t)mask >> (n & 31)) & 1)) return 10;
    return 11;
}

/* The write is conditional and must invalidate the indexed load. */
KEEP int mutate(const struct tags *t, unsigned i, uint16_t *p) {
    if (t->p[i] == 1 || t->p[i] == 2 || (++*p, t->p[i] == 4) ||
        t->p[i] == 5 || t->p[i] == 7 || t->p[i] == 9)
        return 1;
    return 0;
}

int main(void) {
    uint16_t values[2] = {0, 0};
    struct tags t = {values};
    uint64_t mask = UINT64_C(0x80000000000002da);
    for (unsigned x = 0; x < 65536; ++x) {
        values[1] = x;
        unsigned n = x & 63;
        unsigned match = x < 64 && (mask & (UINT64_C(1) << n));
        int expected = !x ? -1 : (match ? 20 : 8);
        if (member(&t, 1, 5) != expected) return 1;
        if (dense(x, 5) != ((x & 255) >= 252 ? 2 : 20)) return 2;
        int in = x == 314 || x == 328 || x == 333 || x == 370 || x == 377;
        if (shifted(x) != in || shifted((UINT64_C(1) << 48) | x)) return 3;
        int bit = mask & (UINT64_C(1) << n) ? (int)(x & 7) :
                  (mask & (1u << (n & 31))) ? 11 : 10;
        if (mixed(x, mask, x) != bit) return 4;
        int hit = x == 1 || x == 2 || x == 3 || x == 4 || x == 6 || x == 8;
        if (mutate(&t, 1, values + 1) != hit) return 5;
        if (values[1] != (uint16_t)(x + (x != 1 && x != 2))) return 6;
    }
    puts("membership passed");
    return 0;
}
