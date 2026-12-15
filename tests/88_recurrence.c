#include <stdint.h>
#include <stdio.h>

#define KEEP static __attribute__((noinline))

KEEP int64_t two(int64_t n)
{
    if (n < 2) return n;
    return two(n - 2) + two(n - 1);
}

KEEP unsigned three(unsigned n)
{
    return n <= 2 ? 7u : (three(n - 3) ^ three(n - 1)) + n * three(n - 2);
}

KEEP uint64_t window(uint64_t n)
{
    if (n < 8) {
        return n;
    } else {
        return window(n - 1) * 31 - window(n - 8) + window(n - 4);
    }
}

KEEP unsigned duplicate(unsigned n)
{
    if (n < 1) return 231u;
    return duplicate(n - 1) * duplicate(n - 1) + n;
}

/* Missing intermediate indices, different conversions, variable
   decrements, and observable calls must keep their own semantics. */
KEEP unsigned sparse(unsigned n)
{
    if (n < 5) return n;
    return sparse(n - 2) - sparse(n - 5);
}

KEEP int narrow(int n)
{
    if ((signed char)n < 2) return n;
    return narrow(n - 1) + narrow(n - 2);
}

KEEP int uneven(int n)
{
    if (n <= 3) return 2;
    return uneven(n - 1) + uneven(n - 2 - (n & 1));
}

static volatile unsigned visits;
KEEP unsigned counted(unsigned n)
{
    ++visits;
    if (n < 2) return n;
    return counted(n - 1) + counted(n - 2);
}

static volatile unsigned salt = 37;
KEEP unsigned observed(unsigned n)
{
    if (n <= 1) return n;
    return observed(n - 1) + observed(n - 2) + salt;
}

int main(void)
{
    for (int n = -3; n <= 22; n++) {
        printf("%lld %d %d\n", (long long)two(n), narrow(n), uneven(n));
        if (n >= 0) {
            visits = 0;
            unsigned r = counted(n);
            printf("%u %llu %u %u %u %u %u\n", three(n),
                   (unsigned long long)window(n), duplicate(n), sparse(n), r, visits, observed(n));
        }
    }
    printf("%d %d\n", narrow(256), narrow(257));
}
