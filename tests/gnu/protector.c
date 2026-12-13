/* Exercise both successful returns and a guard mismatch, without making
   any out-of-bounds accesses. The global variants change the reference
   value while a protected function is active. */
#define NO_GUARD __attribute__((noinline, no_stack_protector))
#define EXPLICIT __attribute__((noinline, stack_protect))
#define KEEP __attribute__((noinline))

volatile unsigned long __stack_chk_guard = 12345;
static volatile int expected;
extern void _Exit(int) __attribute__((regparm(0), noreturn));

NO_GUARD __attribute__((noreturn)) void __stack_chk_fail(void) {
    _Exit(expected == 7 ? 0 : 20);
}

NO_GUARD static void change(void) {
    __stack_chk_guard++;
}

struct record {
    int a;
    unsigned char buf[8];
};

KEEP static long long normal(int a, int b, int c) {
    volatile struct record local = {a, {b}};
    if (local.a < 0) return -1;
    return ((long long)local.a << 32) + local.buf[0] + c;
}

#if defined(__SSP_STRONG__)
KEEP static void escape(int *p) {
    *p = 14;
}
#endif

#ifdef CHECK_INLINE
static __attribute__((always_inline)) inline int with_buffer(int n) {
    volatile unsigned char buf[9];
    buf[5] = n;
    change();
    expected = buf[5];
    return 8;
}

static __attribute__((always_inline)) inline int wrapper(int n) {
    return with_buffer(n);
}

KEEP static int update(int n) {
    return wrapper(n);
}
#else
#if defined(__SSP_EXPLICIT__)
EXPLICIT
#else
KEEP
#endif
static int update(int n) {
#if defined(__SSP__)
    volatile struct record r = {n, {7}};
    n = r.buf[0];
#elif defined(__SSP_STRONG__)
    int local;
    escape(&local);
    n = local / 2;
#endif
    change();
    expected = n;
    return n + 1;
}
#endif

NO_GUARD int main(void) {
    change();
    if (normal(1, 2, 3) != 0x100000005LL || normal(-1, 2, 3) != -1)
        return 1;
#ifdef CHECK_GLOBAL
    update(7);
    return 2;
#else
    return update(7) != 8;
#endif
}
