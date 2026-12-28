// Compile the loops and the reference conversions separately. In particular,
// a cast through unsigned must keep the full range before narrowing.
typedef unsigned long N;
typedef unsigned char B;
typedef unsigned short H;
typedef unsigned W;
typedef int I;
typedef unsigned long long U;
typedef long long S;

#define CASTS(F) \
    F(byte_wide, B, U, i, x) \
    F(sbyte_wide, signed char, S, i, x) \
    F(signed_top, S, I, (S)wide(i), (S)((U)x + 0x80000000ull) >> 32) \
    F(signed_bits, S, I, (S)wide(i), x >> 31) \
    F(signed_more, S, I, (S)wide(i), x >> 33) \
    F(sat_word, U, W, wide(i), x > 0xffffffffu ? 0xffffffffu : x) \
    F(sat_int, S, I, (S)wide(i), x > 2147483647 ? 2147483647 : x < -2147483648ll ? -2147483648ll : x) \
    F(sat_byte, W, B, word(i), x > 255 ? 255 : x) \
    F(sat_half, W, H, word(i), x > 65535 ? 65535 : x) \
    F(word_float, W, float, word(i), x) \
    F(word_double, W, double, word(i), x) \
    F(wide_double, U, double, wide(i), x) \
    F(signed_double, S, double, (S)wide(i), x) \
    F(wide_float, U, float, wide(i), x) \
    F(signed_float, S, float, (S)wide(i), x) \
    F(float_unsigned64, float, U, big_single(i), x) \
    F(double_unsigned64, double, U, big_double(i), x) \
    F(float_signed64, float, S, signed_single(i), x) \
    F(double_signed64, double, S, signed_double_input(i), x) \
    F(mixed_float, S, float, (S)wide(i), (S)((U)x ^ 0x8000000000000000ull)) \
    F(float_word, float, W, single(i), x) \
    F(double_word, double, W, real(i), x) \
    F(float_short, float, H, small(i), x) \
    F(double_short, double, H, small(i), x) \
    F(float_word_short, float, H, single(i), (W)x) \
    F(double_word_short, double, H, real(i), (W)x) \
    F(float_word_byte, float, B, single(i), (W)x) \
    F(double_word_byte, double, B, real(i), (W)x) \
    F(double_signed, double, I, (real(i) < 0 ? -0x1p31 : real(i) - 0x1p31), x)

#ifndef DRIVER
#define KERNEL(name, A, D, input, value) \
    void name(D *restrict d, const A *restrict a, N n) { \
        for (N i = 0; i < n; ++i) { A x = a[i]; d[i] = (D)(value); } \
    }
CASTS(KERNEL)
#else
#include <fenv.h>
#include <stdio.h>
#include <string.h>
#pragma STDC FENV_ACCESS ON

#define LENGTH(a) (sizeof(a) / sizeof *(a))
enum { COUNT = 65537 };

// Include both neighbors of half-way cases at every binary exponent.
static U wide(N i) {
    if (i >= 8192) return 0xb57184249f2f62a7ull * i;
    U start = 1ull << ((i / 16) % 64);
    U half = start >> ((i & 1024) ? 53 : 24);
    U value = start + (i % 8) - 3;
    if (i & 2048) value += half * ((i & 8) ? 3 : 1);
    return (i & 4096) ? -value : value;
}

// Exercise every exponent that can occur on a defined cast, including
// subnormals, the negative fractions truncating to zero, and the last
// representable number below 2^64.
static double big_double(N i) {
    static const double edge[] = {-0x1.fffffffffffffp-1, -0.0, 0, 1, 0x1p63, 0x1.fffffffffffffp63};
    if (i % 5 == 0) return edge[(i / 5) % LENGTH(edge)];
    U raw = ((i % 1087) << 52) | (wide(i) & 0xfffffffffffffull);
    double d;
    memcpy(&d, &raw, sizeof d);
    return d;
}

static float big_single(N i) {
    static const float edge[] = {-0x1.fffffep-1f, -0.0f, 0, 1, 0x1p63f, 0x1.fffffep63f};
    if (i % 5 == 0) return edge[(i / 5) % LENGTH(edge)];
    W raw = ((i % 191) << 23) | (wide(i) & 0x7fffffu);
    float f;
    memcpy(&f, &raw, sizeof f);
    return f;
}

static double signed_double_input(N i) {
    return i % 31 ? big_double(i) * ((i & 1) ? -0.5 : 0.5) : -0x1p63;
}

static float signed_single(N i) {
    return i % 31 ? big_single(i) * ((i & 1) ? -0.5f : 0.5f) : -0x1p63f;
}

static W word(N i) { return (W)wide(i); }
static float single(N i) {
    static const float edge[] = {-0x1.fffffep-1f, -0.0f, 0, 1, 1.75f, 65535.5f,
                                 0x1.fffffep30f, 0x1p31f, 0x1.000002p31f, 0x1.fffffep31f};
    return i % 2 ? edge[(i / 2) % LENGTH(edge)] : (float)(word(i) >> 8) * 256.0f;
}

static double real(N i) {
    static const double edge[] = {-0x1.fffffffffffffp-1, -0.0, 0, 1.25, 65535.75, 0x1.fffffffffffffp30,
                                  0x1p31, 0x1.0000000000001p31, 0x1.fffffffffffffp31};
    return i % 2 ? edge[(i / 2) % LENGTH(edge)] : (double)word(i) + 0.875;
}

static double small(N i) { return (double)(i & 65535) + 0.5; }

static const N lengths[] = {0,1,2,3,4,7,8,9,15,16,17,31,32,33,63,64,65,127,255,COUNT};
#define CHECK(name, A, D, input, value) \
    void name(D *, const A *, N); \
    static int test_##name(int mode) { \
        static A a[COUNT]; static D out[COUNT + 2]; \
        for (N i = 0; i < COUNT; ++i) a[i] = (A)(input); \
        for (N j = 0; j < LENGTH(lengths); ++j) { \
            N n = lengths[j]; \
            out[0] = 17; out[n+1] = 23; \
            if (feclearexcept(FE_ALL_EXCEPT)) return 1; \
            name(out + 1, a, n); \
            if (fetestexcept(FE_INVALID | FE_OVERFLOW) || out[0] != 17 || out[n+1] != 23) { \
                fprintf(stderr, #name " invalid, overflow or stray store, n=%lu, mode=%d\n", n, mode); \
                return 1; \
            } \
            for (N i = 0; i < n; ++i) { \
                A x = a[i]; D expected = (D)(value); \
                if (memcmp(&expected, out + i + 1, sizeof(D))) { \
                    fprintf(stderr, #name " mismatch at %lu of %lu, mode=%d, %a vs %a\n", \
                            i, n, mode, (double)out[i+1], (double)expected); \
                    return 1; \
                } \
            } \
        } \
        return 0; \
    }
CASTS(CHECK)

int main(int argc, char **argv) {
    const int modes[] = {FE_TONEAREST, FE_TOWARDZERO, FE_UPWARD, FE_DOWNWARD};
    for (N m = 0; m < (argc > 1 ? LENGTH(modes) : 1); ++m) {
        if (fesetround(modes[m])) return 1;
#define RUN(name, A, D, input, value) if (test_##name(modes[m])) return 1;
        CASTS(RUN)
    }
    return 0;
}
#endif
