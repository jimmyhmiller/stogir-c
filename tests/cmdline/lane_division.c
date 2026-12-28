// Integer lanes must preserve the caller's floating-point environment.
// Link the kernels against a separately compiled scalar oracle.
typedef unsigned long N;
typedef unsigned char B;
typedef signed char C;
typedef unsigned short H;
typedef short S;
typedef unsigned U;
typedef int I;

#define OPERATIONS(F) \
    F(byte, B, a[i], b[i] | 1u) \
    F(sbyte, C, a[i], b[i] | 1) \
    F(seven, B, a[i], 7u) \
    F(sseven, C, a[i], 7) \
    F(seventeen, H, a[i] & 4095u, 17u) \
    F(near, H, a[i] & 8191u, 19u) \
    F(bounded, U, a[i] & 0x7ffffffu, 31u) \
    F(sbounded, I, a[i] >> 5, 37) \
    F(fixed, U, a[i], 7u) \
    F(sfixed, I, a[i], 13) \
    F(long7, N, a[i], 7ul) \
    F(long13, N, a[i], 13ul) \
    F(long255, N, a[i], 255ul) \
    F(long33, N, a[i], 4294967297ul) \
    F(long63, N, a[i], 9223372036854775749ul) \
    F(slong7, long, a[i], 7l) \
    F(slong13, long, a[i], 13l) \
    F(slong33, long, a[i], 4294967299l) \
    F(half, H, a[i], b[i] | 1u) \
    F(shalf, S, a[i], b[i] | 1) \
    F(word, U, a[i], b[i] | 1u) \
    F(sword, I, a[i], (b[i] & 0x7fffffff) | 1) \
    F(negative, I, a[i] >> 1, b[i] | 1) \
    F(limit, U, a[i] & 0xffffffu, (b[i] & 0xffffffu) | 1u) \
    F(above, U, a[i] & 0x1ffffffu, (b[i] & 0x1ffffffu) | 1u) \
    F(zbyte, U, a[i] & 255u, (b[i] & 255u) | 1u) \
    F(zhalf, U, a[i] & 65535u, (b[i] & 65535u) | 1u) \
    F(mixed, U, a[i] & 65535u, (b[i] & 255u) | 1u) \
    F(wide, U, a[i], (b[i] & 65535u) | 1u) \
    F(shared, U, a[i], k) \
    F(sshared, I, a[i], k)

#ifndef DRIVER
#define KERNEL(name, T, x, y) \
    void quot_##name(T *restrict d, const T *a, const T *b, T k, N n) { \
        for (N i = 0; i < n; ++i) d[i] = (x) / (y); \
    } \
    void rem_##name(T *restrict d, const T *a, const T *b, T k, N n) { \
        for (N i = 0; i < n; ++i) d[i] = (x) % (y); \
    }
OPERATIONS(KERNEL)

// The expression can still be zero after conversion. The conditional
// must keep the division from executing on such a lane.
void guarded(U *restrict d, const U *a, const U *b, N n) {
    for (N i = 0; i < n; ++i) {
        B v = (B)(b[i] | 256u);
        d[i] = v ? a[i] / v : 0;
    }
}

// Both zero and overflow are possible in the unguarded forms.
void unguarded(U *restrict d, const U *a, const U *b, N n) {
    for (N i = 0; i < n; ++i) d[i] = a[i] / b[i];
}
void overflow(I *restrict d, const I *a, const I *b, N n) {
    for (N i = 0; i < n; ++i) d[i] = a[i] % (b[i] | 1);
}
#else
#include <fenv.h>
#include <stdio.h>
#pragma STDC FENV_ACCESS ON

enum { COUNT = 256 * 256 };
static const U edges[] = {
    0, 1, 2, 3, 5, 7, 13, 31, 63, 127, 128, 255, 256, 32767, 32768, 65535,
    65536, 0xffffff, 0x1000000, 0x1000001, 0x1ffffff, 0x7ffffffe, 0x7fffffff,
    0x80000000u, 0x80000001u, 0xfffffffeu, 0xffffffffu,
};
#define LENGTH(a) (sizeof(a) / sizeof(*(a)))
static U seed = 1;
static U next(void) { return seed = 1664525u * seed + 1013904223u; }
static N next_long(void) {
    N high = next();
    return (high << 32) | next();
}
#define CHECK(name, T, x, y) \
    void quot_##name(T *, const T *, const T *, T, N); \
    void rem_##name(T *, const T *, const T *, T, N); \
    static int check_##name(N n, T k) { \
        static T a[COUNT], b[COUNT], q[COUNT + 1], r[COUNT + 1]; \
        for (N i = 0; i < n; ++i) { \
            if (sizeof(T) == 1) { a[i] = (T)i; b[i] = (T)(i >> 8); } \
            else if (sizeof(T) == 8) { \
                /* Cross half-word boundaries, then test full-width products. */ \
                a[i] = i < LENGTH(edges) * LENGTH(edges) \
                       ? (T)(((N)edges[i / LENGTH(edges)] << 32) | edges[i % LENGTH(edges)]) \
                       : (T)next_long(); \
                b[i] = (T)next_long(); \
            } else if (i < LENGTH(edges) * LENGTH(edges)) { \
                a[i] = (T)edges[i / LENGTH(edges)]; b[i] = (T)edges[i % LENGTH(edges)]; \
            } else { a[i] = (T)next(); b[i] = (T)next(); } \
            q[i] = (T)51; r[i] = (T)85; \
        } \
        q[n] = r[n] = 37; \
        quot_##name(q, a, b, k, n); \
        rem_##name(r, a, b, k, n); \
        if (q[n] != 37 || r[n] != 37) return 1; \
        for (N i = 0; i < n; ++i) { \
            if (q[i] != (T)((x) / (y)) || r[i] != (T)((x) % (y))) { \
                fprintf(stderr, #name " at %lu/%lu, %lx / %lx got %lx rem %lx\n", \
                        i, n, (N)(x), (N)(y), (N)q[i], (N)r[i]); \
                return 1; \
            } \
        } \
        return 0; \
    }
OPERATIONS(CHECK)
void guarded(U *, const U *, const U *, N);

int main(void) {
    const int modes[] = {FE_TONEAREST, FE_TOWARDZERO, FE_UPWARD, FE_DOWNWARD};
    for (N m = 0; m < LENGTH(modes); ++m) {
        if (fesetround(modes[m]) || feclearexcept(FE_ALL_EXCEPT)) return 1;
        if ((m & 1) && feraiseexcept(FE_DIVBYZERO)) return 1;
        int flags = fetestexcept(FE_ALL_EXCEPT);
        for (N j = 0; j <= 130; ++j) {
            N n = j == 130 ? COUNT : j;
#define RUN(name, T, x, y) if (check_##name(n, 3)) return 1;
            OPERATIONS(RUN)
        }
        for (N j = 1; j < LENGTH(edges); ++j) {
            if (check_shared(2049, edges[j])) return 1;
            if ((I)edges[j] != -1 && check_sshared(2049, (I)edges[j])) return 1;
        }
        U d[513], a[513], b[513];
        for (N i = 0; i < LENGTH(a); ++i) {
            a[i] = next();
            b[i] = i * 256 + i % 17;
        }
        guarded(d, a, b, LENGTH(a));
        for (N i = 0; i < LENGTH(a); ++i) {
            B den = (B)b[i];
            if (d[i] != (den ? a[i] / den : 0)) return 1;
        }
        if (fetestexcept(FE_ALL_EXCEPT) != flags || fegetround() != modes[m]) {
            fprintf(stderr, "integer division changed the floating-point environment\n");
            return 1;
        }
    }
    return 0;
}
#endif
