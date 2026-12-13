// Attributes on a type in a parameter list do not introduce a nested declarator.
static int run(int (__attribute__((mode(SI))) int value));
static int twice(int n) { return n * 2; }
static int run(int (*fn)(int)) { return fn(3); }
static int shared(int n) __attribute__((noinline, aligned(32)));
static int shared(int n) { return n + 2; }
extern int alias(int n) __attribute__((copy(shared), alias("shared")));

static const char k = 19;
static const double scale = (double)k + 0.5;
static const int delta = &"alpine"[5] - &"alpine"[2];

static int test(int n) {
    int result;
    __asm__("addl %2,%0" : "=r,r"(result) : "%0,0"(n), "r,i"(7) : "cc");
#if !defined(__i386__) || !defined(__PIC__)
    __asm__ volatile("# symbol %0" : : "s"("packet"));
#endif
    __asm__ goto("testl %0,%0; jz %l2 # %2" : "+r"(result) : : "cc" : zero);
    return result;
zero:
    return -19;
}

static int immediate(int n) {
    int x = n ? 3 : 4;
    __asm__ volatile("" : "+r"(x));
    x = 13;
    if (__builtin_constant_p(x))
        __asm__ volatile("addl %1,%0" : "+r"(n) : "i"(x) : "cc");
    else
        n += x;
    return n;
}

int main(void) {
    if (test(1) != 8 || test(-7) != -19) return 1;
    if (alias(1) != 3 || run(twice) != 6) return 2;
    if (scale != 19.5 || delta != 3) return 3;
    if (immediate(9) != 22) return 4;
    long double a[2] = {-5.0L, -9.0L};
    int i = 0;
    __asm__("fabs" : "+t"(a[i++]));
    if (i != 1 || a[0] != 5.0L || a[1] != -9.0L) return 5;
    return 0;
}
