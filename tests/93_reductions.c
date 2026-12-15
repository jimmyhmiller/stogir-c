#include <stdint.h>
/* Also compiled freestanding for the AArch64 vectorization checks. */
extern int printf(const char *, ...);

#define KEEP static __attribute__((noinline))

KEEP int zeros(const unsigned char *p, unsigned n, int seed)
{
    for (unsigned i = 0; i < n; i++)
        seed += p[i] == 0;
    return seed;
}

KEEP unsigned present(const signed char *a, unsigned n, unsigned count)
{
    for (unsigned i = 0; i < n; ++i)
        if (a[i]) count++;
    return count;
}

KEEP uint64_t sum(const uint32_t *p, unsigned long n, uint64_t v)
{
    while (n--) v += *p++;
    return v;
}

KEEP uint64_t indexed(const uint32_t *p, unsigned long n)
{
    uint64_t v = 12345;
    for (unsigned long i = 0; i < n; ++i) v += p[i];
    return v;
}

/* The products are exact. A consumer of a new sum must see the
   update on the same iteration, even across lanes. */
KEEP double pair(const double *p, int n, double x, double y)
{
    double a = 0, b = 0;
    for (int i = 0; i < n; i++) {
        x -= p[2*i] * 2;
        y -= p[2*i+1] * 2;
        a += x * 3;
        b += y * 3;
    }
    return (a + x * 2) - (b * 5 + y * 7);
}

KEEP double chain(const double *p, int n, double x, double y)
{
    for (int i = 0; i < n; i++) {
        x += y * p[2*i];
        y += x * p[2*i+1];
    }
    return x + y;
}

int main(void)
{
    static unsigned char bytes[16320];
    static uint32_t words[16320];
    static const unsigned sizes[] = {
        0, 1, 3, 4, 5, 7, 8, 9, 15, 16, 17, 31, 32, 63, 64, 65, 127, 128, 129,
        8127, 8128, 8129, 8192, 16255, 16256, 16257, 16319
    };
    uint64_t h = 0;
    for (int mode = 0; mode < 3; ++mode) {
        for (unsigned i = 0; i < 16320; ++i) {
            bytes[i] = mode == 0 ? 0 : mode == 1 ? 255 : (i % 7 ? i : 0);
            words[i] = mode == 0 ? 0xffffffffu : mode == 1 ? 0x80000000u : i * 2654435761u;
        }
        for (unsigned j = 0; j < sizeof sizes / sizeof *sizes; ++j) {
            unsigned n = sizes[j], k = j & 1;
            h = h * 31 + zeros(bytes + k, n, -21);
            h = h * 17 + present((const signed char *)bytes + k, n, ~4u);
            h = h * 19 + sum(words + k, n, ~h);
            h ^= indexed(words + k, n);
        }
    }
    printf("%llu\n", (unsigned long long)h);
    const double p[] = {1, 2, -3, 8, 5, -2, 4, 9, 5, 8};
    for (int i = 0; i <= 5; i++)
        printf("%.0f %.0f\n", pair(p, i, 7, 1), chain(p, i, 2, 3));
}
