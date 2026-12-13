#include <stdio.h>

struct bits {
    unsigned n:20;
    unsigned big:31;
    unsigned full:32;
    unsigned long long m:24;
    signed k:9;
};

static volatile struct bits s = {165, 44, 2, 5, -2};

int main(void) {
    int minus = -1;
    int seq = 0;
    printf("%d %d %d\n", (0, s.n) < minus, (0, s.big) < minus, (0, s.full) < minus);
    printf("%d\n", (seq++, s.n) < minus);
    printf("%d %d %d\n", seq, (unsigned)s.n < minus, (0, s.m) < minus);
    printf("%d\n", (s.n = 5) < minus);
    printf("%d\n", (++s.n) < minus);
    printf("%d\n", (s.n += 1) < minus);
    printf("%d %d %d\n", (s.k ? s.n : s.m) < minus, -s.n < 0, ~s.m < 0);
    s.n /= -2;
    printf("%u %d\n", s.n, (0, s.k) < 0);
    return 0;
}
