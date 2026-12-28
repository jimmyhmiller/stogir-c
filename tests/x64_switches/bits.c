// Bits counted and numbers rounded, for -march and the -m switches of x86-64: whatever
// instructions it may use, it prints the same.
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define NOINLINE __attribute__((noinline))
NOINLINE int clz32(unsigned x) { return __builtin_clz(x); }
NOINLINE int clz64(uint64_t x) { return __builtin_clzll(x); }
NOINLINE int ctz32(unsigned x) { return __builtin_ctz(x); }
NOINLINE int ctz64(uint64_t x) { return __builtin_ctzll(x); }
NOINLINE int clz32_or(unsigned x) { return x ? __builtin_clz(x) : 32; }
NOINLINE int clz64_or(uint64_t x) { return x ? __builtin_clzll(x) : 64; }
NOINLINE int ctz32_or(unsigned x) { return x ? __builtin_ctz(x) : 32; }
NOINLINE int ctz64_or(uint64_t x) { return x ? __builtin_ctzll(x) : 64; }
NOINLINE int ffs32(int x) { return __builtin_ffs(x); }
NOINLINE int ffs64(long long x) { return __builtin_ffsll(x); }
NOINLINE int pop8(unsigned char x) { return __builtin_popcount(x); }
NOINLINE int pop32(unsigned x) { return __builtin_popcount(x); }
NOINLINE int pop64(uint64_t x) { return __builtin_popcountll(x); }
NOINLINE int parity(uint64_t x) { return __builtin_parityll(x); }
// Idioms that are made one count.
NOINLINE int pop_loop(uint64_t x) { int n = 0; while (x) { x &= x - 1; n++; } return n; }
NOINLINE int pop_fields(uint64_t x) {
    x -= x >> 1 & 0x5555555555555555;
    x = (x & 0x3333333333333333) + (x >> 2 & 0x3333333333333333);
    x = (x + (x >> 4)) & 0x0f0f0f0f0f0f0f0f;
    return x * 0x0101010101010101 >> 56;
}
NOINLINE int pop_array(const uint64_t *a, int n) { int s = 0; for (int i = 0; i < n; i++) s += __builtin_popcountll(a[i]); return s; }

// Whole vectors, a shift by a number that is not known, and the lowest bit taken off.
NOINLINE void sums(float *restrict to, const float *a, const float *b, int n) { for (int i = 0; i < n; i++) to[i] = a[i] * 0.5f + b[i]; }
NOINLINE uint64_t shifted(uint64_t x, int n) { return (x << (n & 63)) ^ (x >> (n & 31)); }
NOINLINE uint64_t lowest_off(uint64_t x) { return x & (x - 1); }

#define ROUNDINGS(X) X(floor, floorf) X(ceil, ceilf) X(trunc, truncf) X(round, roundf) X(rint, rintf) X(nearbyint, nearbyintf)
#define EACH(f, single) NOINLINE double f##_d(double x) { return f(x); } NOINLINE float f##_f(float x) { return single(x); } \
    NOINLINE void f##_all(double *p, int n) { for (int i = 0; i < n; i++) p[i] = f(p[i]); }
ROUNDINGS(EACH)

static uint64_t bits(double x) { uint64_t u; memcpy(&u, &x, 8); return x != x ? 1 : u; }

int main(void) {
    uint64_t v[200], state = 0x9e3779b97f4a7c15;
    for (int i = 0; i < 200; i++) {
        state = (state ^ state >> 29) * 0xbf58476d1ce4e5b9;
        state ^= state >> 32;
        v[i] = i == 0 ? 0 : i == 1 ? ~0ull : i < 66 ? 1ull << (i - 2) : i & 1 ? state >> (i & 63) : state << (i & 63);
    }
    for (int i = 0; i < 200; i++) {
        uint64_t x = v[i];
        if (x) printf("%d %d ", clz64(x), ctz64(x));
        if ((unsigned)x) printf("%d %d ", clz32(x), ctz32(x));
        printf("%d %d %d %d %d %d ", clz32_or(x), clz64_or(x), ctz32_or(x), ctz64_or(x), ffs32(x), ffs64(x));
        printf("%d %d %d %d %d %d\n", pop8(x), pop32(x), pop64(x), parity(x), pop_loop(x), pop_fields(x));
    }
    printf("%d\n", pop_array(v, 200));
    float a[203], b[203], to[203];
    for (int i = 0; i < 203; i++) a[i] = (float)(i * 7 % 101), b[i] = (float)(i * 13 % 89) - 40;
    sums(to, a, b, 203);
    for (int i = 0; i < 203; i++) printf("%g ", to[i]);
    for (int i = 0; i < 200; i++) printf("%llx %llx ", (unsigned long long)shifted(v[i], i), (unsigned long long)lowest_off(v[i]));
    puts("");
    static const double at[] = {0, 0.25, 0.49999999999999994, 0.5, 0.75, 1, 1.5, 2.5, 3.5, 8388607.5, 8388608, 8388609,
        1e9 + 0.5, 4503599627370495.5, 4503599627370496, 4503599627370497, 9007199254740993, 1e300, 5e-324, INFINITY, NAN};
    enum { N = sizeof at / sizeof *at };
    double all[2 * N];
    for (int i = 0; i < N; i++) all[2 * i] = at[i], all[2 * i + 1] = -at[i];
#define SHOW(f, single) for (int i = 0; i < 2 * N; i++) printf("%llx %llx ", (unsigned long long)bits(f##_d(all[i])), (unsigned long long)bits(f##_f(all[i]))); \
    { double copy[2 * N]; memcpy(copy, all, sizeof all); f##_all(copy, 2 * N); \
      for (int i = 0; i < 2 * N; i++) printf("%llx ", (unsigned long long)bits(copy[i])); } puts(#f);
    ROUNDINGS(SHOW)
    return 0;
}
