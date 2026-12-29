// Only the selected side may read the optional tables. A scalar read
// that can see an earlier store must stay in the loop.
#include <stdio.h>
#include <stdint.h>
#define NOINLINE __attribute__((noinline))
typedef struct { unsigned x, y; } Pair;
typedef struct { const Pair *left, *right; } Options;
typedef struct { unsigned v[7]; } Row;

NOINLINE unsigned select_tables(unsigned enabled, const Options *tables,
                                 const unsigned *keys, unsigned n) {
    unsigned total = 0;
    for (unsigned i = 0; i < n; ++i) {
        unsigned x;
        if (enabled) {
            const Pair *a = tables->left, *b = tables->right;
            unsigned k = keys[i];
            if (k > 37) k += b->x;
            else k ^= a->y;
            x = a->x * k + b->y + k * k;
        } else x = i;
        total = total * 3 + x;
    }
    return total;
}

NOINLINE unsigned gaps(unsigned enabled, const Options *tables, Row *out,
                       const unsigned *keys, unsigned n) {
    unsigned total = 0, last = 0;
    for (unsigned i = 0; i < n; ++i) {
        unsigned x;
        if (enabled) {
            const Pair *a = tables->left, *b = tables->right;
            unsigned k = keys[i];
            if (k > 37) k += b->x;
            x = a->x * k + b->y + k * k;
        } else x = i;
        total = total * 3 + x;
        while (last < keys[i]) {
            out[last].v[0] = x;
            out[last].v[3] = i;
            ++last;
        }
    }
    return total;
}

NOINLINE unsigned changing(unsigned enabled, const Pair *p, unsigned *out,
                           const unsigned *keys, unsigned n) {
    unsigned total = 0;
    for (unsigned i = 0; i < n; ++i) {
        unsigned x = enabled ? p->x * keys[i] + p->y : i;
        total += x;
        *out = x ^ 17;
    }
    return total;
}

NOINLINE unsigned early_exit(unsigned enabled, const Pair *p,
                             const unsigned *keys, unsigned n) {
    unsigned total = 0;
    for (unsigned i = 0; i < n; ++i) {
        unsigned x = i;
        if (enabled) {
            if (keys[i] == 99) break;
            x = p->x + p->y * keys[i];
        }
        total = (total + x) ^ i;
    }
    return total;
}

NOINLINE void range(Row *r, int a, int b) {
    for (int i = a; i < b; ++i) {
        r[i].v[0] = 0x40000000;
        r[i].v[3] = 1;
    }
}

int main(void) {
    unsigned keys[129], seed = 11;
    Row rows[130] = {0};
    unsigned sum = 0;
    for (unsigned n = 0; n <= 129; ++n) {
        for (unsigned i = 0; i < 129; ++i) {
            seed = 1664525u * seed + 1013904223u;
            keys[i] = seed % 130;
        }
        Pair a = {seed, n}, b = {n, seed ^ n};
        Options options = {&a, &b};
        sum += select_tables(0, NULL, keys, n);
        sum += select_tables(1, &options, keys, n);
        sum ^= gaps(0, NULL, rows, keys, n);
        sum ^= gaps(1, &options, rows, keys, n);
        sum += changing(1, &a, &a.x, keys, n);
        sum += changing(1, &a, &a.y, keys, n);
        sum ^= early_exit(1, &a, keys, n);
        keys[0] = 99;
        sum += early_exit(1, NULL, keys, n);
        range(rows, 1, (int)n);
        range(rows, INT32_MAX, INT32_MIN);
        for (unsigned i = 0; i < 130; ++i)
            for (unsigned j = 0; j < 7; ++j)
                sum = (sum + rows[i].v[j]) * 33;
    }
    printf("%u\n", sum);
    return 0;
}
