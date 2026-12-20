// Division by a constant as one product, for each width, and how sums with constants compare.
#include <stdio.h>
#define F __attribute__((noinline))
#define DIVIDED(T, N, K)                                                                                     \
    F T div_##N##_##K(T x) { return x / K; }                                                                 \
    F T rem_##N##_##K(T x) { return x % K; }                                                                 \
    F int all_##N##_##K(T x) { return x % K == 0; }                                                          \
    F void each_##N##_##K(T *p, int n) {                                                                     \
        for (int i = 0; i < n; i++) p[i] = p[i] / K + p[i] % K;                                              \
    }
#define WIDTHS(K)                                                                                            \
    DIVIDED(unsigned char, u8, K)                                                                            \
    DIVIDED(signed char, s8, K) DIVIDED(unsigned short, u16, K) DIVIDED(short, s16, K)                       \
        DIVIDED(unsigned, u32, K) DIVIDED(int, s32, K) DIVIDED(unsigned long, u64, K) DIVIDED(long, s64, K)
#define LARGE(K)                                                                                             \
    DIVIDED(unsigned, u32, K) DIVIDED(int, s32, K) DIVIDED(unsigned long, u64, K) DIVIDED(long, s64, K)
WIDTHS(3)
WIDTHS(7) WIDTHS(10) WIDTHS(28) WIDTHS(100) LARGE(641) LARGE(86400) LARGE(1000000007) LARGE(2147483647)
#define SUMS(T, N, K, L)                                                                                     \
    F int less_##N(T x) { return x + K < L; }                                                                \
    F int most_##N(T x) { return x - K <= L; }                                                               \
    F int more_##N(T x) { return x + K > L; }                                                                \
    F int same_##N(T x) { return x - K == L; }                                                               \
    F T pick_##N(T x, T y) { return x + K >= L ? y : x; }
    SUMS(unsigned, a, 5u, 3u) SUMS(unsigned, b, 100u, 4000000000u) SUMS(unsigned long, c, 48ul, 10ul)
        SUMS(short, d, 300, 20000) SUMS(unsigned char, e, 250, 255) SUMS(long, f, 9l, 70l) unsigned long sum;
#define ONE(T, N, K)                                                                                         \
    {                                                                                                        \
        T v = x, p[9];                                                                                       \
        sum = sum * 31 + (unsigned long)div_##N##_##K(v);                                                    \
        sum = sum * 31 + (unsigned long)rem_##N##_##K(v) + all_##N##_##K(v);                                 \
        for (int i = 0; i < 9; i++) p[i] = x >> i;                                                           \
        each_##N##_##K(p, 9);                                                                                \
        for (int i = 0; i < 9; i++) sum = sum * 31 + (unsigned long)p[i];                                    \
    }
#define EACH(K)                                                                                              \
    ONE(unsigned char, u8, K) ONE(signed char, s8, K) ONE(unsigned short, u16, K) ONE(short, s16, K) BIG(K)
#define BIG(K) ONE(unsigned, u32, K) ONE(int, s32, K) ONE(unsigned long, u64, K) ONE(long, s64, K)
#define SEEN(T, N)                                                                                           \
    {                                                                                                        \
        T v = x;                                                                                             \
        printf("%d%d%d%d%d ", less_##N(v), most_##N(v), more_##N(v), same_##N(v), pick_##N(v, 1) == 1);      \
    }
int main(void) {
    unsigned long at[] = {0,          1,          2,          5,          6,          8,          10,
                          27,         28,         79,         99,         100,        127,        128,
                          200,        255,        641,        20300,      32767,      32768,      65535,
                          86399,      1000000006, 2147483646, 2147483647, 2147483648, 4000000100, 4294967295,
                          4294967296, 1ul << 62,  ~0ul - 47,  ~0ul - 8,   ~0ul};
    for (int j = 0; j < 33; j++) {
        unsigned long x = at[j];
        if (x < 1ul << 62 || x > ~0ul - 100) {
            SEEN(unsigned, a)
            SEEN(unsigned, b) SEEN(unsigned long, c) SEEN(short, d) SEEN(unsigned char, e) SEEN(long, f)
        }
        EACH(3)
        EACH(7) EACH(10) EACH(28) EACH(100) BIG(641) BIG(86400) BIG(1000000007) BIG(2147483647)
            printf("%lx\n", sum);
    }
}
