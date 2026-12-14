#include <limits.h>
#include <stdio.h>

typedef unsigned U;
#define NOINLINE __attribute__((noinline))

NOINLINE int mix(U *d, const U *s, int i, int end) {
    do {
        d[i] = s[i] ^ (U)i;
        ++i;
    } while (i < end);
    return i;
}

NOINLINE long long wide(U *d, const U *s, long long i, int end) {
    while (i < end) {
        d[i] = s[i] + ((U)i << 9);
        i += 1;
    }
    return i;
}

NOINLINE long long series(U *d, long long i, long long end) {
    for (; i < end; i++)
        d[i] = (U)i * (U)i;
    return i;
}

NOINLINE U tags(U *d, U i, U end) {
    for (; i < end; ++i)
        d[i] ^= i;
    return i;
}

/* In this comparison a negative wide index is less than any unsigned
   word. Converting the counter to a word before comparing changes that. */
NOINLINE void compare(U *d, long long i, long long end, U k) {
    for (; i < end; ++i)
        d[i] = i < k;
}

int main(void) {
    U a[176], b[176];
    /* The difference of these signed endpoints wraps to a small positive
       number. Neither empty range permits the first store. */
    if (series(a, LLONG_MAX, LLONG_MIN + 40) != LLONG_MAX) return 1;
    if (tags(a, UINT_MAX, 50) != UINT_MAX) return 2;
    compare(a + 8, -8, 65, 3);
    for (int i = -8; i < 65; ++i)
        if (a[8 + i] != (U)(i < 3)) return 3;

    U state = 71;
    for (int delta = -17; delta <= 17; ++delta) {
        for (int n = 0; n <= 65; ++n) {
            for (int j = 0; j < 176; ++j) {
                state = state * 1664525u + 1013904223u;
                a[j] = b[j] = state;
            }
            U *d = a + 32 + delta;
            volatile U *ref = b + 32 + delta;
            int start = delta % 7;
            int end = start + n;
            int last = n ? end : start + 1;
            if (mix(d, a + 32, start, end) != last) return 4;
            for (int i = start; i < last; ++i)
                ref[i] = b[32 + i] ^ (U)i;
            for (int j = 0; j < 176; ++j)
                if (a[j] != b[j]) return 5;

            if (wide(d, a + 32, start, end) != end) return 6;
            for (int i = start; i < end; ++i)
                ref[i] = b[32 + i] + ((U)i << 9);
            for (int j = 0; j < 176; ++j)
                if (a[j] != b[j]) return 7;

            if (series(d, start, end) != end) return 8;
            for (int i = start; i < end; ++i)
                ref[i] = (U)i * (U)i;
            if (tags(d, 2, 2 + n) != (U)(2 + n)) return 9;
            for (int i = 2; i < 2 + n; ++i)
                ref[i] ^= i;
            for (int j = 0; j < 176; ++j)
                if (a[j] != b[j]) return 10;
        }
    }
    puts("ok");
    return 0;
}
