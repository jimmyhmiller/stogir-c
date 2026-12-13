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

int main(int argc, char **argv)
{
    return choose(7) != 3 || choose(9) != 12 || probe(argc) != argc + 3 ||
           product(2, 2.5, 12) != 30;
}
