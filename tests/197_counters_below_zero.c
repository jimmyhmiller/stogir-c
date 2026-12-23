/* Loops counted by every size of integer, from below zero, across it and near the end of what the
 * type holds, by each comparison: how often they go round is worked out by the vectorizers, the
 * unroller and what makes a formula of a loop. Each is done alone and inside another, with bounds that
 * are read and with ones that are known. */
#include <stdio.h>
#define KEEP __attribute__((noinline))
typedef signed char sc; typedef unsigned char uc; typedef unsigned short us; typedef unsigned un;
static uc buf[2048], other[2048];
static unsigned long all;
static volatile long from_, to_;

#define BODIES(X, T, O, ON) \
    X(T, O, ON, sum, s += j) X(T, O, ON, squares, s = (long)((unsigned long)s + (unsigned long)j * j)) X(T, O, ON, mixed, s = (long)((unsigned long)s * 3 + j)) \
    X(T, O, ON, reads, s += *q++) X(T, O, ON, masked, s += p[(int)j & 127]) X(T, O, ON, fills, q[k++] = 7) \
    X(T, O, ON, copies, q[k] = r[k]; k++) X(T, O, ON, strides, q += 3; s ^= *q) X(T, O, ON, most, if (j > s) s = j) \
    X(T, O, ON, falls, k -= 2; s += k) X(T, O, ON, shifts, s ^= (long)((unsigned long)j << 3)) X(T, O, ON, puts, *q++ = j; s++) \
    X(T, O, ON, odd, s += j & 1) X(T, O, ON, thirds, s += j / 3) X(T, O, ON, floats, f += j)

#define LOOP(T, O, FROM, TO, ...) for (T j = FROM; j O TO; j++) { __VA_ARGS__; }
#define DEFINE(T, O, ON, NAME, ...) \
    KEEP long NAME##_##T##_##ON(uc *p, uc *restrict r, T from, T to) { \
        long s = 0, k = 0; double f = 0; uc *q = p + 100; \
        LOOP(T, O, from, to, __VA_ARGS__) return (unsigned long)s + k + (long)f; } \
    KEEP long NAME##_##T##_##ON##_in(uc *p, uc *restrict r, T from, T to) { \
        long s = 0; double f = 0; \
        for (int i = 0; i < 9; i++) { long k = 0; uc *q = p + 100 + i; LOOP(T, O, from, to, __VA_ARGS__) p[1900 + i] += s; } \
        return (unsigned long)s + (long)f; } \
    /* what is written lies where another round of the outer loop reads */ \
    KEEP long NAME##_##T##_##ON##_near(uc *p, uc *restrict r, T from, T to) { \
        unsigned long all = 0; double f = 0; \
        for (int i = 0; i < 40; i++) { long k = 0, s = 0; uc *q = p + 100; LOOP(T, O, from, to, __VA_ARGS__) p[101 + i] = s; all += s; } \
        return all + (long)f; } \
    KEEP long NAME##_##T##_##ON##_known(uc *p, uc *restrict r) { \
        long s = 0, k = 0; double f = 0; uc *q = p + 100; \
        LOOP(T, O, (T)-3, (T)((T)-3 + 13), __VA_ARGS__) \
        LOOP(T, O, (T)-90, (T)-20, __VA_ARGS__) return (unsigned long)s + k + (long)f; }

#define FRESH for (int i = 0; i < 2048; i++) { buf[i] = i * 7 + (i >> 5); other[i] = i * 13; }
#define ADD(V) { FRESH long v = V; all = all * 31 + v; for (int i = 0; i < 2048; i++) all = all * 31 + buf[i]; }
#define CALL(T, O, ON, NAME, ...) \
    ADD(NAME##_##T##_##ON(buf, other, from_, to_)) ADD(NAME##_##T##_##ON##_in(buf, other, from_, to_)) \
    ADD(NAME##_##T##_##ON##_near(buf, other, from_, to_)) if ((T)-3 < (T)10) ADD(NAME##_##T##_##ON##_known(buf, other))

#define TYPE(T) BODIES(DEFINE, T, <, lt) BODIES(DEFINE, T, <=, le) BODIES(DEFINE, T, !=, ne) \
    KEEP void run_##T(long from, long to) { from_ = from; to_ = to; all = 0; \
        BODIES(CALL, T, <, lt) BODIES(CALL, T, <=, le) BODIES(CALL, T, !=, ne) printf(#T " %ld %ld: %lu\n", from, to, all); }
TYPE(sc) TYPE(short) TYPE(int) TYPE(long) TYPE(uc) TYPE(us) TYPE(un)

int main(void)
{
    run_sc(-3, 10); run_sc(-40, 100); run_sc(-128, -100); run_sc(100, 120); run_sc(5, 5);
    run_short(-3, 10); run_short(-40, 300); run_short(-32768, -32700); run_short(-1, 70);
    run_int(-3, 10); run_int(-40, 300); run_int(-2147483647, -2147483600); run_int(2147483500, 2147483600);
    run_long(-3, 10); run_long(-40, 300); run_long(-5000000000, -4999999900);
    run_uc(200, 250); run_uc(3, 10); run_us(65400, 65500); run_us(3, 300);
    run_un(4294967000, 4294967200); run_un(3, 300);
}
