// The kernels are compiled separately from the scalar checks.
typedef unsigned long N;
typedef signed char I;
typedef unsigned char B;
typedef short S;
typedef unsigned short H;
typedef unsigned W;

#ifndef DRIVER
#define QUARTER(T, K) \
void quarter_##T##K(T *restrict d, const T *a, const T *b, const T *c, N n) { \
    for (N i = 0; i < n; ++i) d[i] = (a[i] + 2*b[i] + c[i] + K) >> 2; \
}

#define PAIRS(T) \
void add_##T(int *restrict d, const T *a, N n) { \
    for (N i = 0; i < n; ++i) d[i] = a[2*i] + a[2*i+1]; \
} \
void subtract_##T(int *restrict d, const T *a, N n) { \
    for (N i = 0; i < n; ++i) d[i] = a[2*i] - a[2*i+1]; \
} \
void reverse_##T(int *restrict d, const T *a, N n) { \
    for (N i = 0; i < n; ++i) d[i] = a[2*i+1] - a[2*i]; \
}

#define NARROW(T) \
void together_##T(T *restrict d, const T *a, N n) { \
    for (N i = 0; i < n; ++i) d[i] = a[2*i] + a[2*i+1]; \
} \
void difference_##T(T *restrict d, const T *a, N n) { \
    for (N i = 0; i < n; ++i) d[i] = a[2*i] - a[2*i+1]; \
}

void wrap(B *restrict d, const B *a, const B *b, const B *c, N n) {
    for (N i = 0; i < n; ++i) d[i] = (B)(a[i] + 2*b[i] + c[i] + 2) >> 2;
}

#else
#define QUARTER(T, K) void quarter_##T##K(T *, const T *, const T *, const T *, N);
#define PAIRS(T) \
void add_##T(int *, const T *, N); \
void subtract_##T(int *, const T *, N); \
void reverse_##T(int *, const T *, N);
#define NARROW(T) \
void together_##T(T *, const T *, N); \
void difference_##T(T *, const T *, N);
void wrap(B *, const B *, const B *, const B *, N);
#endif

#define ALL(T) QUARTER(T, 0) QUARTER(T, 1) QUARTER(T, 2) QUARTER(T, 3)
ALL(B)
ALL(I)
ALL(H)
ALL(S)
PAIRS(S)
PAIRS(H)
NARROW(H)
NARROW(W)

#ifdef DRIVER
// Check every possible sum of the outer bytes against every middle
// byte. Include the signed extremes and a non-vector-sized tail.
enum { count = 511 * 256 + 7 };
#define CHECK(T, OFFSET, SCALE) \
static int check_##T(void) { \
    static T a[count], b[count], c[count], q[4][count]; \
    for (N i = 0; i < count; ++i) { \
        int sum = (i / 256) % 511, lo = sum / 2; \
        a[i] = (lo - OFFSET) * SCALE; \
        c[i] = (sum - lo - OFFSET) * SCALE; \
        b[i] = ((int)(i % 256) - OFFSET) * SCALE; \
    } \
    quarter_##T##0(q[0], a, b, c, count); \
    quarter_##T##1(q[1], a, b, c, count); \
    quarter_##T##2(q[2], a, b, c, count); \
    quarter_##T##3(q[3], a, b, c, count); \
    for (int k = 0; k < 4; ++k) { \
        for (N i = 0; i < count; ++i) { \
            int x = a[i] + 2*b[i] + c[i] + k; \
            int expected = x < 0 ? -((3 - x) / 4) : x / 4; \
            if (q[k][i] != expected) return k+1; \
        } \
    } \
    if (sizeof(T) == 1 && OFFSET == 0) { \
        wrap((B *)q[0], (B *)a, (B *)b, (B *)c, count); \
        for (N i = 0; i < count; ++i) { \
            if (q[0][i] != (B)(a[i] + 2*b[i] + c[i] + 2) / 4) return 5; \
        } \
    } \
    return 0; \
}
CHECK(B, 0, 1)
CHECK(I, 128, 1)
CHECK(H, 0, 257)
CHECK(S, 128, 256)

#define CHECK_PAIRS(T) \
static int pairs_##T(void) { \
    static T a[count*2]; \
    static int d[count], e[count], f[count]; \
    for (N i = 0; i < count; ++i) { \
        a[2*i] = (T)i; \
        a[2*i+1] = i < 65536 ? (T)(i ^ 65535) : (T)(i*113 + 719); \
    } \
    add_##T(d, a, count); \
    subtract_##T(e, a, count); \
    reverse_##T(f, a, count); \
    for (N i = 0; i < count; ++i) { \
        int x = a[2*i], y = a[2*i+1]; \
        if (d[i] != x+y || e[i] != x-y || f[i] != y-x) return 1; \
    } \
    return 0; \
}
CHECK_PAIRS(S)
CHECK_PAIRS(H)

// These results wrap in the input type. In particular, a signed
// negative halfword sum must survive packing without saturation.
#define CHECK_NARROW(T) \
static int narrow_##T(void) { \
    T in[2*513], sum[514], diff[514]; \
    for (N i = 0; i < 2*513; ++i) in[i] = 2789459723u*i + 0xf001f000u; \
    for (N n = 0; n <= 513; ++n) { \
        sum[n] = diff[n] = 197; \
        together_##T(sum, in, n); \
        difference_##T(diff, in, n); \
        if (sum[n] != 197 || diff[n] != 197) return 1; \
        for (N i = 0; i < n; ++i) { \
            T x = in[2*i], y = in[2*i+1]; \
            if (sum[i] != (T)(x+y) || diff[i] != (T)(x-y)) return 2; \
        } \
    } \
    return 0; \
}
CHECK_NARROW(H)
CHECK_NARROW(W)

int main(void) {
    if (check_B()) return 1;
    if (check_I()) return 2;
    if (check_H()) return 3;
    if (check_S()) return 4;
    if (pairs_S()) return 5;
    if (pairs_H()) return 6;
    if (narrow_H()) return 7;
    if (narrow_W()) return 8;
    return 0;
}
#endif
