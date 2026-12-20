// Loops that only count, up or down, by one or more, with bounds of each kind.
#include <stdio.h>
int ticks;
__attribute__((noinline)) void tick(void) { ticks++; }
__attribute__((noinline)) long up(int n, long x) {
    for (int i = 0; i < n; i++) {
        tick();
        x = x * 3 + 1;
    }
    return x;
}
__attribute__((noinline)) long up_to(unsigned n, long x) {
    for (unsigned i = 5; i <= n; i++) {
        tick();
        x ^= x >> 3;
    }
    return x;
}
__attribute__((noinline)) long by_three(int n, long x) {
    for (int i = -3; i < n; i += 3) {
        tick();
        x += ticks;
    }
    return x;
}
__attribute__((noinline)) long none_left(long x) {
    int i = 8;
    do {
        x = x * 5 + 3;
        tick();
    } while (--i);
    return x;
}
__attribute__((noinline)) long first_less(long x) {
    unsigned long i = 9;
    while (--i) {
        tick();
        if (x == 77) break;
        x += 11;
    }
    return x;
}
__attribute__((noinline)) long while_any(long n, long x) {
    for (long i = n; i; i--) {
        x = x * 3 + 1;
        tick();
    }
    return x;
}
__attribute__((noinline)) long fixed(long x) {
    for (int i = 0; i != 17; i++) {
        tick();
        x = (x + i) * 3 % 1001;
    }
    return x;
}
__attribute__((noinline)) long short_counter(int n, long x) {
    for (short i = 0; i < (short)n; i++) {
        tick();
        x++;
    }
    return x;
}
int main(void) {
    int v[] = {1, 2, 3, 5, 9, 18, 0, -4};
    for (int i = 0; i < 8; i++) {
        int n = v[i];
        printf("%ld %ld %ld %ld %ld %ld %ld %ld %d\n", up(n, i), up_to(n & 31, 1000 + i), by_three(n, i),
               none_left(i), first_less(i * 11), while_any(n & 31, i), fixed(i), short_counter(n, i), ticks);
    }
}
