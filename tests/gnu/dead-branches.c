#include <stdarg.h>

extern void should_not_link(void);

/* A case can enter the middle of a branch with no ordinary predecessor. */
static int choose(int code)
{
    int value = 0;
    switch (code) {
    case 7:
        value++;
        if (0) {
            should_not_link();
    case 9:
            value += 10;
        }
        value += 2;
    }
    return value;
}

/* A case inside a disabled switch cannot be selected from outside it.
   A named label at the same depth can still be reached. */
int disabled(int cmd, const int *p)
{
    if (0 && !p) {
        switch (cmd) {
        case 1: should_not_link(); goto out;
        case 2: should_not_link(); goto out;
        }
    }
out:
    return cmd;
}

int enter(int cmd)
{
    if (cmd)
        goto target;
    if (0) {
        switch (cmd) {
        case 1:
        target:
            return 8;
        }
    }
    return 7;
}

static void __attribute__((noreturn, noinline)) stop(void)
{
    __builtin_trap();
}

/* As in kunit_skip, the only path through the macro never returns. */
void skip(void)
{
    if (1) do {
        do { __asm__ volatile ("" ::: "memory"); } while (0);
        stop();
    } while (0);
    should_not_link();
}

int escape(int n)
{
    do {
        if (n == 1)
            break;
        if (n == 2)
            continue;
        stop();
    } while (0);
    return n + 8;
}

/* At -O0, even the direct emitter must skip the immediate-only operand
   when constant_p returns false. */
static int probe(int count)
{
    int n = count + 3;
    if (__builtin_constant_p(n))
        __asm__ volatile ("# %0" :: "i" (n));
    return n;
}

/* With C99 inline semantics these helpers have no external definition. */
inline __attribute__((always_inline)) int consume(va_list args)
{
    return va_arg(args, int);
}

inline __attribute__((always_inline)) int scale(va_list args)
{
    double d = va_arg(args, double);
    return (int)(d * consume(args));
}

static int product(int count, ...)
{
    va_list args;
    va_start(args, count);
    int v = scale(args);
    va_end(args);
    return v;
}

/* With connection tracking disabled, a kernel accessor jumps to the
   fallback from inside a byte swap. The unused value and its consumers
   cannot add instructions to the block ending in the jump. */
struct result { int n, m; };

static inline __attribute__((always_inline)) unsigned swapped(int n)
{
    if (n)
        return __builtin_bswap32(({ goto fallback; 0u; }));
    return 12;
fallback:
    return 19;
}

struct result aggregate(int n)
{
    struct result initial = {1, 2};
    if (n)
        return ({ goto out; initial; });
    return initial;
out:
    return (struct result){3, 4};
}

int early(int n)
{
    if (n)
        return 1 + ({ return 17; 0; });
    return 5;
}

int main(int argc, char **argv)
{
    return choose(7) != 3 || choose(9) != 12 || probe(argc) != argc + 3 ||
           disabled(1, 0) != 1 || enter(0) != 7 || enter(1) != 8 ||
           escape(1) != 9 || escape(2) != 10 ||
           swapped(0) != 12 || swapped(1) != 19 ||
           early(0) != 5 || early(1) != 17 ||
           aggregate(0).n != 1 || aggregate(1).m != 4 ||
           product(2, 2.5, 12) != 30;
}
