#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#define KEEP __attribute__((noinline))

/* The low word of the widened operation is the result, sign-extended once. */
KEEP int64_t add32(int32_t a, int32_t b) { return (int32_t)((int64_t)a + b); }
KEEP int64_t sub32(int32_t a, int32_t b) { return (int32_t)((int64_t)a - b); }
KEEP int64_t mul32(int32_t a, int32_t b) { return (int32_t)((int64_t)a * b); }

KEEP uint64_t unsigned_words(uint32_t a, uint32_t b, uint32_t *out) {
    uint64_t product = (uint64_t)a * b;
    out[0] = (uint32_t)((uint64_t)a + b);
    out[1] = (uint32_t)((uint64_t)a - b);
    out[2] = (uint32_t)product;
    out[3] = (uint32_t)((uint64_t)b * b);
    return product;
}

KEEP int64_t compare(const uint32_t *a, const uint32_t *b, ptrdiff_t n) {
    while (--n >= 0) {
        /* The digits are bounded by 2^30-1. */
        int32_t diff = (int32_t)a[n] - (int32_t)b[n];
        if (diff) return diff;
    }
    return 0;
}

int main(void) {
    uint32_t edge[] = {0, 1, 2, 0x7fffffff, 0x80000000u, 0x80000001u, 0xfffffffeu, 0xffffffffu};
    for (int i = 0; i < 8; ++i) {
        for (int j = 0; j < 8; ++j) {
            uint32_t a = edge[i], b = edge[j], out[4];
            if (add32(a, b) != (int32_t)(a + b)) return 1;
            if (sub32(a, b) != (int32_t)(a - b)) return 2;
            if (mul32(a, b) != (int32_t)(a * b)) return 3;
            uint64_t wide = unsigned_words(a, b, out);
            if (wide != (uint64_t)a * b) return 4;
            if (out[0] != a + b || out[1] != a - b || out[2] != a * b || out[3] != b * b) return 5;
        }
    }
    uint32_t a[] = {0x3fffffff, 256, 0, 1}, b[] = {0, 256, 0x3ffffffe, 1};
    if (compare(a, b, 4) != -0x3ffffffe || compare(a, b, 2) != 0x3fffffff) return 6;
    if (compare(a, a, 4) || compare(b, b, 0)) return 7;
    puts("narrow arithmetic passed");
    return 0;
}
