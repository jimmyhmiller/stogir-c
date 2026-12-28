/* Diagnostic control for misr. The benchmark calls seed48 once and
   ignores the old state. It then draws exclusively from lrand48. */
#include <stdlib.h>

static unsigned long long bench_state;
static void bench_seed(const unsigned short *seed) {
    bench_state = seed[0] | (unsigned long long)seed[1] << 16 |
                  (unsigned long long)seed[2] << 32;
}
static long bench_random(void) {
    bench_state = (bench_state * 0x5deece66dULL + 11) & 0xffffffffffffULL;
    return (long)(bench_state >> 17);
}

#define seed48 bench_seed
#define lrand48 bench_random
