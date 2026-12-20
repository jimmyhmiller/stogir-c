// Small tables nothing writes: what is asked of an entry is asked of where it is.
#include <stdio.h>
static const int ring[8] = {0, 5, 5, 5, 9, 2, 5, 0};
static const unsigned char kind[12] = {1, 1, 2, 2, 2, 0, 3, 0, 1, 2, 200, 255};
static const short power[15] = {1, 2, 4, 8, 16, 32, 64, 128, 256, 512, 1024, 2048, 4096, 8192, 16384};
static const signed char same[4] = {-3, -3, -3, -3};
__attribute__((noinline)) int is_five(int i) { return ring[i & 7] == 5; }
__attribute__((noinline)) int not_two(unsigned i) {
    if (kind[i % 12] != 2) return 3;
    return 4;
}
__attribute__((noinline)) int above(int i) { return kind[i] > 100 ? i : -i; }
__attribute__((noinline)) int has(int i) { return (ring[i] & 4) != 0; }
__attribute__((noinline)) int below_zero(int i) { return same[i] < 0; }
__attribute__((noinline)) int places(int v) {
    int i;
    for (i = 0; i < 15; i++)
        if (v < power[i]) break;
    return i;
}
__attribute__((noinline)) int both(int i) { return kind[i] == 1 || ring[i & 7] == 0; }
int main(void) {
    for (int i = 0; i < 8; i++)
        printf("%d%d%d%d%d%d ", is_five(i + 8 * i), not_two(i * 5), above(i + 4), has(i), below_zero(i & 3),
               both(i + 4));
    for (int v = -2; v < 40000; v = v * 2 + 3) printf("%d ", places(v));
    printf("\n");
}
