// What a unit's own objects begin with, and whether anything writes them.
#include <stdio.h>
static int near[10] = {1, 2, 4, 8, 16, 32, 64, -128, 256, 512};
static long last = 42;
static int cnt = 5;
static unsigned char uc = 200;
static short neg = -3;
static int grow_;
static int two = 7;
static unsigned w = 0x80000000u;
static int ch = 3;
static int wr[4] = {1, 2, 3, 4};
static signed char sc = 100;
__attribute__((noinline)) double rnd(double m) {
    last = (last * 3877 + 29573) % 139968;
    return m * last / 139968;
}
__attribute__((noinline)) int n1(int i, int b) { return (near[i] & b) != 0; }
__attribute__((noinline)) int f(int x) {
    cnt = x % 10;
    return cnt / 4;
}
__attribute__((noinline)) int g(void) { return cnt / 4; }
__attribute__((noinline)) int g2(void) { return uc >> 1; }
__attribute__((noinline)) int g3(void) { return neg / 2; }
__attribute__((noinline)) void up(void) {
    grow_++;
    two = (two * 3) & 1023;
    uc = uc + 1;
    ch = ch ? ch - 1 : 9;
    sc = (sc + 1) % 127;
    w = w / 2;
}
__attribute__((noinline)) int g4(void) { return grow_ / 3 + two / 8 + ch % 4 + sc / 3 + (int)(w / 3); }
__attribute__((noinline)) int wr1(int i) {
    wr[i & 3] = i;
    return wr[(i + 1) & 3];
}
static short power2[15] = {1,     2,     4,     8,     0x10,   0x20,   0x40,  0x80,
                           0x100, 0x200, 0x400, 0x800, 0x1000, 0x2000, 0x4000};
static int quan(int val, short *table, int size) {
    int i;
    for (i = 0; i < size; i++)
        if (val < *table++) break;
    return i;
}
static int third(short *t) { return t[3]; }
int fourth(void) { return third(power2); }
int places(int v) { return quan(v, power2, 15); }
int which(int v, short *t, int n) { return quan(v, t, n); }
int main() {
    double s = 0;
    unsigned long t = 0;
    for (int i = 0; i < 200; i++) {
        s += rnd(3.0);
        t = t * 31 + n1(i % 10, i * 7) + f(i * 13 - 1000) + g() + g2() + g3();
        up();
        t += g4() + wr1(i);
    }
    printf("%.10f %lu %ld %d\n", s, t, last, cnt);
    cnt = 0;
    printf("%d %d %d\n", fourth(), places(9), which(300, power2, 15));
    return 0;
}
