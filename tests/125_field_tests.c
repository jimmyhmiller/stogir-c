// A comparison can move a constant into the original field position.
// Check all consumers, especially raw uses and out-of-mask comparisons.
extern int printf(const char *, ...);
#define KEEP static __attribute__((noinline))
typedef unsigned long U;

KEEP U classify(U x, U y)
{
    U field = (x >> 2) & 48;
    if (field == 0) return x;
    if (field == 16) return y + 1;
    if (32 == field) return y * x;
    if (field != 48) return 0;
    return x + 7;
}

KEEP U direct(unsigned x)
{
    unsigned field = (x >> 5) & 17;
    return (field == 0) + 3 * (1 != field) + 7 * (field == 16) + 9 * (field == 17);
}

KEEP U shared(U x, U y)
{
    U field = (x >> 6) & 13;
    if (field == 0) return y;
    if (field == 5) return ~y;
    return field + (field == y) + (field == 2);
}

KEEP U high(unsigned x)
{
    unsigned field = (x >> 30) & 7;
    return (field == 3) + 3 * (field == 7) + 9 * (field == 0);
}

int main(void)
{
    U h = 1;
    for (unsigned i = 0; i < 4096; ++i) {
        U x = (h << 12) | i;
        h = h * 31 + classify(x, h) + direct(x) + shared(x, i & 15) + high(x);
    }
    printf("%lu\n", h);
}
