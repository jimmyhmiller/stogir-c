#include <stdio.h>
unsigned worker(unsigned x, unsigned y) {
    x += (x << 3) ^ (y >> 4);
    x *= 71297;
    x ^= (x >> 16);
    return x + y;
}
__attribute__((noinline)) unsigned opaque(unsigned x) { return x * 43; }
unsigned apply(unsigned x) { return worker(x, 37) + opaque(x); }
int main(int argc, char **argv) {
    (void)argv;
    printf("%u\n", apply(argc));
}
