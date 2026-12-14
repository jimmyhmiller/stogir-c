#include <stddef.h>
#include <stdio.h>

typedef unsigned U;

/* The flag is constant across iterations. Overlap can still force the
   scalar loop, and both versions must use the right starting point for
   the tail. The last two factors are deliberately unsuitable as flags. */
#define EXPR(flag) ((((x[i] - y[i]) | k) >> 7) - ((x[i] & k) * (y[i] >> 14)) * (flag))
#define LOOP(name, qual, expr)                                                 \
    __attribute__((noinline)) void name(qual U *x, const qual U *y, size_t n, U k) { \
        for (size_t i = 0; i < n; ++i) x[i] = (expr);                        \
    }
#define PAIR(name, expr) LOOP(name, , expr) LOOP(ref_##name, volatile, expr)
PAIR(bit, EXPR(k & 1u))
PAIR(test, (U)(k > 1u) * ((y[i] & k) * (x[i] >> 14)))
PAIR(wide, EXPR(k & 3u))
PAIR(varying, EXPR(y[i] >> 31))

int main(void) {
    U a[128], b[128], state = 7u;
    const U keys[] = {0, 1, 2, 3, 0x80000000u, ~0u};
    for (int d = -12; d <= 12; ++d) {
        for (size_t n = 0; n <= 65; ++n) {
            for (size_t t = 0; t < sizeof keys / sizeof *keys; ++t) {
                for (int j = 0; j < 128; ++j) {
                    state = state * 1664525u + 1013904223u;
                    a[j] = b[j] = state;
                }
#define CHECK(name) do {                                          \
                    name(a + 16 + d, a + 16, n, keys[t]);         \
                    ref_##name(b + 16 + d, b + 16, n, keys[t]);   \
                    for (int j = 0; j < 128; ++j)                 \
                        if (a[j] != b[j]) return __LINE__;        \
                } while (0)
                CHECK(bit);
                CHECK(test);
                CHECK(wide);
                CHECK(varying);
            }
        }
    }
    puts("store gates ok");
}
