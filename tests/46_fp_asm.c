#include <stdio.h>
#if (defined(__x86_64__) || defined(__i386__)) && defined(__linux__)

typedef unsigned lane __attribute__((vector_size(16)));
static __attribute__((noinline)) int check(double x, long double y) {
    double d;
    float f = 3.25f;
    int n;
    __asm__("sqrtsd %1, %0" : "=x"(d) : "x"(x) : "xmm0");
    __asm__("addss %0, %0" : "+x"(f));
    __asm__("cvttsd2si %1, %0" : "=r"(n) : "x"(d));
    lane v = { 1, 2, 3, 4 };
    __asm__("paddd %0, %0" : "+x"(v));
    if (f != 6.5f || d != 6 || n != 6 || v[0] != 2 || v[3] != 8)
        return 1;

    long double z;
    __asm__("fabs" : "=t"(z) : "0"(y));
    unsigned short sw;
    do {
        __asm__("fprem; fnstsw %%ax" : "+t"(z), "=a"(sw) : "u"(4.0L));
    } while (sw & 0x400);
    long long r;
    __asm__("fistpll %0" : "=m"(r) : "t"(z) : "st");
    return z != 3 || r != 3;
}

int main(void) {
    /* More than eight trips detects values left on the x87 stack. */
    for (int i = 0; i < 64; ++i) {
        if (check(36, -19)) return 1;
    }
    puts("ok");
}
#else
int main(void) { return 0; }
#endif
