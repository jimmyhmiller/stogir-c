/* The driver is compiled separately by Clang without optimization. Use
   unsigned left operands and mask counts at the promoted type's width.
   A narrow result can be zero even when the source shift is defined. */
typedef unsigned char B;
typedef unsigned short H;
typedef unsigned int W;
typedef unsigned long long D;
typedef unsigned long N;

#define TURNS(F, name, T, mask) \
    F(right_##name, T, (x >> (s & mask)) | ((D)x << ((0u - s) & mask))) \
    F(left_##name, T, ((D)x << (s & mask)) | (x >> ((0u - s) & mask)))
#define SHIFTS(F, name, T, S) \
    F(up_##name, T, (D)x << (s & 63)) \
    F(down_##name, T, (D)x >> (s & 63)) \
    F(signed_##name, T, (long long)(S)x >> (s & 63))
#define OPERATIONS(F) \
    TURNS(F, byte, B, 7) \
    TURNS(F, half, H, 15) \
    TURNS(F, word, W, 31) \
    TURNS(F, wide, D, 63) \
    SHIFTS(F, byte, B, signed char) \
    SHIFTS(F, half, H, short) \
    SHIFTS(F, wide, D, long long)

#ifndef DRIVER
#define KERNEL(name, T, expression) \
    void name(T *restrict d, const T *a, const T *b, N n) { \
        for (N i = 0; i < n; ++i) { \
            T x = a[i], s = b[i]; \
            d[i] = (T)(expression); \
        } \
    }
OPERATIONS(KERNEL)
#else
#include <stdio.h>
#define CHECK(name, T, expression) \
    extern void name(T *, const T *, const T *, N); \
    static int test_##name(void) { \
        static T a[65570], b[65570], d[65570]; \
        for (N i = 0; i < 65570; ++i) { \
            a[i] = sizeof(T) == 1 ? (B)((i >> 8) ^ i) : (T)(i * 0x6a09e667f3bcc909ull); \
            b[i] = (T)i; \
        } \
        const N lengths[] = {0,1,7,15,16,17,31,32,33,63,64,65,127,128,129,65537}; \
        for (N k = 0; k < sizeof lengths / sizeof *lengths; ++k) { \
            N n = lengths[k]; \
            d[0] = 17; d[n+1] = 23; \
            name(d+1, a, b, n); \
            if (d[0] != 17 || d[n+1] != 23) return 1; \
            for (N i = 0; i < n; ++i) { \
                T x = a[i], s = b[i]; \
                if (d[i+1] != (T)(expression)) { \
                    fprintf(stderr, #name " mismatch at %lu of %lu\n", i, n); \
                    return 1; \
                } \
            } \
        } \
        return 0; \
    }
OPERATIONS(CHECK)
int main(void) {
#define RUN(name, T, expression) if (test_##name()) return 1;
    OPERATIONS(RUN)
    return 0;
}
#endif
