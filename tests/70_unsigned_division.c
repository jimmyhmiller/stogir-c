#include <stdint.h>
#include <stdio.h>

#define DIVREM(name, T, divisor)                                            \
    __attribute__((noinline)) T name(T x, T *r) {                           \
        *r = x % (T)(divisor);                                             \
        return x / (T)(divisor);                                           \
    }                                                                      \
    static int name##_check(T x) {                                         \
        volatile T d = (T)(divisor);                                       \
        T r, q = name(x, &r);                                              \
        return q != x / d || r != x % d;                                   \
    }

/* Direct reciprocal, reciprocal with correction, and a divisor with
 * the top bit set. Always check both results against a runtime divisor. */
DIVREM(decimal64, uint64_t, 10)
DIVREM(sevenths64, uint64_t, 7)
DIVREM(high64, uint64_t, UINT64_C(0x8000000000000001))
DIVREM(near64, uint64_t, UINT64_C(0x7fffffffffffffff))
DIVREM(decimal32, uint32_t, 10)
DIVREM(sevenths32, uint32_t, 7)
DIVREM(high32, uint32_t, 0x80000001u)
DIVREM(near32, uint32_t, 0x7fffffffu)

static int check(uint64_t x) {
    return decimal64_check(x) || sevenths64_check(x) || high64_check(x) || near64_check(x)
        || decimal32_check(x) || sevenths32_check(x) || high32_check(x) || near32_check(x);
}

int main(void) {
    for (int bit = 0; bit < 64; ++bit) {
        uint64_t top = UINT64_C(1) << bit;
        for (int i = -10; i <= 10; ++i)
            if (check(top + i)) return 1;
    }
    uint64_t x = 1;
    for (int i = 0; i < 8192; ++i) {
        x = x * UINT64_C(6364136223846793005) + 1;
        if (check(x)) return 2;
    }
    puts("unsigned division passed");
    return 0;
}
