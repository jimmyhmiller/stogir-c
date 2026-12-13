/* Exercise x86 division with a runtime divisor. The final fault tests
   the target's behavior, outside the cases for which ISO C defines a
   result. A fault in any skipped arm is a failure. */
#include <signal.h>
#include <stdlib.h>

static volatile sig_atomic_t ready;
static volatile int zero;
static volatile int output;

static void fault(int sig) {
    _Exit(ready && sig == SIGFPE ? 0 : 10);
}

#define PAIR(name, type)                                                  \
    static __attribute__((noinline)) type name(type x, type y, int rem) { \
        if (!y) return 42;                                                \
        return rem ? x % y : x / y;                                       \
    }

PAIR(si, int)
PAIR(ui, unsigned)
PAIR(sl, long long)
PAIR(ul, unsigned long long)

#ifdef __OPTIMIZE__
/* After inlining, the divisor is known. The check must leave no
   reference to the link-time error, just as for a literal divisor. */
extern void field_does_not_fit(void);

static inline __attribute__((always_inline))
unsigned long long mask(unsigned long long field) {
    unsigned long long low = field & -field;
    return field / low;
}

static inline __attribute__((always_inline))
unsigned pack(unsigned value, unsigned field) {
    if (__builtin_constant_p(value) && (value & ~mask(field)))
        field_does_not_fit();
    return (value & mask(field)) * (field & -field);
}
#endif

int main(void) {
#ifdef __OPTIMIZE__
    if (pack(53, 0x7f00) != 0x3500) return 8;
#endif
    if (signal(SIGFPE, fault) == SIG_ERR) return 1;
    if (si(-25, 7, 0) != -3 || si(25, -7, 1) != 4) return 2;
    if (ui(-1U, 13, 0) != 330382099U || ui(-1U, 13, 1) != 8U) return 3;
    if (sl(-0x100000001LL, 3, 0) != -1431655765 ||
        sl(-0x100000001LL, 3, 1) != -2) return 4;
    if (ul(-1ULL, 0x100000001ULL, 0) != 0xffffffffULL ||
        ul(-1ULL, 0x100000001ULL, 1) != 0) return 5;
    if (si(3, zero, 1) != 42 || ui(3, zero, 0) != 42 ||
        sl(3, zero, 0) != 42 || ul(3, zero, 1) != 42) return 6;
    ready = 1;
    output = (zero + 31) / zero;
    return 7;
}
