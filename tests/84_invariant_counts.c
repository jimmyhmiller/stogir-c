#include <stddef.h>
#include <stdio.h>

typedef unsigned U;

/* A repeated stream cancels. The remaining predicate multiplies the
   number of iterations, which can be zero even for nonzero bounds. */
__attribute__((noinline))
U matches(const U *x, size_t n, U seed)
{
    U value = seed;
    for (size_t i = 0; i < n; ++i)
        value += ((U)((x[i] - x[i]) < seed) << 25) == (x[i] - x[i]);
    return value;
}

__attribute__((noinline))
U sum(const U *x, int start, int end, U value, U step, int *after)
{
    int i;
    for (i = start; i < end; ++i)
        value += ((x[i] ^ x[i]) | step);
    *after = i;
    return value;
}

__attribute__((noinline))
U toggle(const U *x, int start, int end, U value, U step, int *after)
{
    int i = start;
    while (i < end) {
        value ^= ((x[i] - x[i]) + step);
        ++i;
    }
    *after = i;
    return value;
}

int main(void)
{
    U a[96];
    for (U i = 0; i < 96; ++i) a[i] = i * 2654435761U;
    if (matches(NULL, 0, 5) != 5) return 1;
    for (size_t n = 0; n <= 96; ++n)
        if (matches(a, n, 0) != n || matches(a, n, ~0U) != ~0U) return 2;
    for (int start = -32; start <= 32; ++start) {
        for (int end = -32; end <= 32; ++end) {
            const U *x = start < end ? a + 32 : NULL;
            U seed = (U)start * 31337, step = ~((U)end * 777);
            U count = end > start ? (U)(end - start) : 0;
            int last = start < end ? end : start;
            int after = 99;
            if (sum(x, start, end, seed, step, &after) != seed + step * count ||
                after != last) return 3;
            after = 99;
            if (toggle(x, start, end, seed, step, &after) != (seed ^ (count % 2 ? step : 0)) ||
                after != last) return 4;
        }
    }
    puts("ok");
    return 0;
}
