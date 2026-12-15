#include <stdio.h>
#include <stdint.h>

#define KEEP static __attribute__((noinline))
#define EXPAND static inline __attribute__((always_inline))

static unsigned events;
static void finish(int *x) { events = events * 7 + (unsigned)*x; }

KEEP int leaf(int x) { events = events * 3 + 1; return -2 * x - 1; }
KEEP uint64_t big(unsigned x) { return UINT64_C(0xfedcba9876543210) + x; }

EXPAND int choose(int x)
{
    if (x < 0) return leaf(-x);
    if (x == 0) return 5;
    return leaf(x + 2);
}

EXPAND int via(int x) { return choose(x + 1); }
EXPAND uint64_t wide(unsigned x) { return big(x ^ 3); }
KEEP int forward(int x) { return via(x); }
KEEP uint64_t large(unsigned x) { return wide(x); }

/* Neither the inner nor the outer cleanup can be skipped or moved
   before the leaf call. Non-tail users still need the converted value. */
EXPAND int inner(int x)
{
    int y __attribute__((cleanup(finish))) = x;
    return choose(x - 1);
}

KEEP int outer(int x)
{
    int guard __attribute__((cleanup(finish))) = x + 7;
    return inner(x);
}

KEEP int own(int x) { return inner(x); }
KEEP int64_t extend(int x) { return via(x); }
KEEP int adjust(int x) { return 3 + via(x); }
KEEP int narrow(unsigned x) { return (uint16_t)wide(x); }

int main(void)
{
    for (int i = -7; i <= 7; ++i) {
        int a = forward(i);
        int b = outer(i);
        int c = own(i);
        long long d = extend(i);
        int e = adjust(i);
        printf("%d %d %d %lld %d %d %llx %u\n", a, b, c, d, e, narrow(i),
               (unsigned long long)large(i), events);
    }
}
