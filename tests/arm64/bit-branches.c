// Each inline assembly block takes the place of a single marker.
// Branches over them must use labels after the marker is expanded.
#define TEST(name, expr, both)                 \
    __attribute__((noinline))                  \
    static int name(unsigned long x) {         \
        if (expr) {                            \
            __asm__ volatile("nop; nop; nop"); \
            return 1;                          \
        }                                      \
        if (both) __asm__ volatile("nop");     \
        return 0;                              \
    }

TEST(low, x & 1, 0)
TEST(clear31, !(x & (1UL << 31)), 1)
TEST(high, x & (1UL << 32), 0)
TEST(clear63, (long)x >= 0, 1)

int main(void) {
    for (int i = 0; i < 64; ++i) {
        unsigned long x = 1UL << i;
        if (low(x) != (i == 0) || clear31(x) != (i != 31)) return 1;
        if (high(x) != (i == 32) || clear63(x) != (i != 63)) return 2;
        if (low(~x) != (i != 0) || clear31(~x) != (i == 31)) return 3;
        if (high(~x) != (i != 32) || clear63(~x) != (i == 63)) return 4;
    }
    return 0;
}
