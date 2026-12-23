// A loop whose counter is known where it is first come to and not on the way
// back, with others set alike on both ways. Small code shares how the two ways
// end, and the way back still has to test the counter.
#include <stdio.h>

#define TURNS(name, before, again)                                         \
    __attribute__((noinline)) static long name(volatile long *p, long n)   \
    {                                                                      \
        long k, i, j;                                                      \
        if (!n) { i = p[1]; j = p[1]; k = p[6]; p[1] = j; }                \
        else { before }                                                    \
        while (i > 0) {                                                    \
            p[1] += j;                                                     \
            p[2] += k;                                                     \
            if (p[7]++ > 9) return -1;                                     \
            if (!p[4]) { again }                                           \
            else { i = p[1]; j = p[4]; k = p[2]; p[1] = j; }               \
        }                                                                  \
        return p[7] + p[0];                                                \
    }

TURNS(ijk, i = 5; j = 7; k = 9;, i = p[5]; j = 7; k = 9;)
TURNS(ikj, i = 5; k = 9; j = 7;, i = p[5]; k = 9; j = 7;)
TURNS(jik, j = 7; i = 5; k = 9;, j = 7; i = p[5]; k = 9;)
TURNS(jki, j = 7; k = 9; i = 5;, j = 7; k = 9; i = p[5];)
TURNS(kij, k = 9; i = 5; j = 7;, k = 9; i = p[5]; j = 7;)
TURNS(kji, k = 9; j = 7; i = 5;, i = p[5]; k = 9; j = 7;)

int main(void)
{
    long (*all[])(volatile long *, long) = { ijk, ikj, jik, jki, kij, kji };
    for (int f = 0; f < 6; f++) {
        for (int n = 0; n < 2; n++) {
            for (int next = 0; next < 2; next++) {
                long p[8] = { 0, 0, 0, 0, 0, next, 0, 0 };
                printf("%ld ", all[f](p, n));
                printf("%ld %ld%s", p[1], p[2], next ? "\n" : ", ");
            }
        }
    }
}
