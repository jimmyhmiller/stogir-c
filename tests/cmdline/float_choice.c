// The selected value can have a different width than the comparison.
// Exercise every sign bit of zeros, infinities and NaNs on both paths.
#ifndef DRIVER
#define PICK(T, U, name, op) \
U pick_##T##_##U##_##name(T a, T b, U x, U y) { return a op b ? x : y; }
#else
#include <stdint.h>
#include <stdio.h>
#include <string.h>
static const union { uint32_t u; float x; } values_float[] = {
    {0}, {0x80000000}, {0x3fc00000}, {0xbfc00000}, {0x7f800000}, {0xff800000},
    {0x7fc00015}, {0xffc00117}, {0x7f800013}, {0xff800037}
};
static const union { uint64_t u; double x; } values_double[] = {
    {0}, {0x8000000000000000}, {0x3ff8000000000000}, {0xbff8000000000000},
    {0x7ff0000000000000}, {0xfff0000000000000}, {0x7ff8000000000015},
    {0xfff8000000000117}, {0x7ff0000000000013}, {0xfff0000000000037}
};
#define N(T) (sizeof values_##T / sizeof values_##T[0])
#define PICK(T, U, name, op) \
U pick_##T##_##U##_##name(T, T, U, U); \
static int check_##T##_##U##_##name(void) { \
    for (unsigned i = 0; i < N(T); ++i) for (unsigned j = 0; j < N(T); ++j) { \
        T a = values_##T[i].x, b = values_##T[j].x; \
        for (unsigned k = 0; k < N(U); ++k) { \
            U x = values_##U[k].x, y = values_##U[k ^ 1].x; \
            U result = pick_##T##_##U##_##name(a, b, x, y); \
            if (memcmp(&result, a op b ? &x : &y, sizeof(U))) { \
                fprintf(stderr, "%s %s %s inputs %u %u %u\n", #T, #op, #U, i, j, k); \
                return 1; \
            } \
        } \
    } \
    return 0; \
}
#endif

#define PICKS(T, U) PICK(T, U, eq, ==) PICK(T, U, ne, !=) PICK(T, U, lt, <) PICK(T, U, le, <=)
PICKS(float, float)
PICKS(float, double)
PICKS(double, float)
PICKS(double, double)

// A tie preserves the index. Magnitudes may use a strict comparison
// for the value alone, while signed zeros in the raw data may differ.
#ifndef DRIVER
#define HIGHEST(name, T, value) \
int name(const T *a, int n, T *out) { \
    T best = value(a[0]); \
    int at = 0; \
    for (int i = 1; i < n; ++i) { \
        T x = value(a[i]); \
        if (x <= best) continue; \
        best = x; \
        at = i; \
    } \
    *out = best; \
    return at; \
}
#else
#define HIGHEST(name, T, value) \
int name(const T *, int, T *); \
static int check_##name(void) { \
    T a[257], got; \
    for (unsigned p = 0; p < N(T); ++p) for (unsigned q = 0; q < N(T); ++q) { \
        a[0] = values_##T[p].x; \
        T best = value(a[0]); \
        int at = 0; \
        for (int i = 1; i < 257; ++i) { \
            a[i] = values_##T[i % 3 ? q : p].x; \
            T x = value(a[i]); \
            if (!(x <= best)) { best = x; at = i; } \
            if (name(a, i + 1, &got) != at || memcmp(&best, &got, sizeof got)) { \
                fprintf(stderr, "%s inputs %u %u size %d\n", #name, p, q, i + 1); \
                return 1; \
            } \
        } \
    } \
    return 0; \
}
#endif
#define RAW(x) (x)
HIGHEST(largest_f, float, RAW)
HIGHEST(largest_d, double, RAW)
HIGHEST(magnitude_f, float, __builtin_fabsf)
HIGHEST(magnitude_d, double, __builtin_fabs)

#ifdef DRIVER
#define CHECK(T, U) (check_##T##_##U##_eq() || check_##T##_##U##_ne() || \
                     check_##T##_##U##_lt() || check_##T##_##U##_le())
int main(void) {
    return CHECK(float, float) || CHECK(float, double) || CHECK(double, float) || CHECK(double, double) ||
           check_largest_f() || check_largest_d() || check_magnitude_f() || check_magnitude_d();
}
#endif
