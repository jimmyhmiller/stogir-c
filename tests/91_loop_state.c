#include <stdint.h>
#include <stdio.h>

#define KEEP static __attribute__((noinline))

/* Testing a zero count must not read either pointer. A source element
   may also be the destination of a store on a previous iteration. */
KEEP void total(int *dst, const int *src, unsigned n)
{
    for (unsigned i = 0; i < n; i++)
        *dst += src[i];
}

KEEP int running(int *dst, const unsigned *src, unsigned n)
{
    *dst = 3;
    for (unsigned i = 0; i < n; i++)
        *dst += (int)src[i];
    return *dst;
}

KEEP unsigned after_scan(unsigned *a, unsigned *b, const unsigned *ids,
                         unsigned n, int write)
{
    unsigned old = *a, sum = 0;
    while (n--) {
        unsigned i = *ids++;
        if (i & 1) continue;
        if (write) b[i] += i;
        sum += b[i];
    }
    return (old + 13 * *a) ^ sum ^ n;
}

KEEP uint64_t skip(uint64_t n, const unsigned *p)
{
    uint64_t total = 0;
    while (n--) {
        unsigned v = *p++;
        if (v & 2) continue;
        total += v + n;
    }
    return n ^ (total << 17);
}

KEEP unsigned search(int *a, int lo, int hi, int target)
{
    while (a[lo] < target) lo++;
    while (a[hi] > target) hi--;
    int left = a[lo], right = a[hi];
    if (lo <= hi) {
        a[lo++] = right;
        a[hi--] = left;
    }
    return (unsigned)(13 * left + right) ^ ((unsigned)lo << 16) ^ (unsigned)hi;
}

KEEP int nested(int x, int n)
{
    for (int i = 0; i < n; ++i)
        for (int j = x; j < i; ++j)
            if (j % 3 == 1) x = j + 1;
    return x;
}

int main(void)
{
    int a[64];
    unsigned ids[64], b[64], h = 0;
    total(NULL, NULL, 0);
    for (int i = 0; i < 64; ++i) ids[i] = (i * 7 + 3) % 23;
    for (unsigned n = 0; n < 50; ++n) {
        for (int i = 0; i < 64; ++i) a[i] = b[i] = i + 1;
        total(a + 9, a, n);
        h = h * 37 + a[9] + running(a + 1, (unsigned *)a, n);
        h ^= after_scan(b + 12, b, ids, n, 1);
        h = h * 31 + after_scan(b, b, ids, n, 0);
        printf("%llu ", (unsigned long long)skip(n, ids));
        for (int i = 0; i < 64; ++i) a[i] = i - 32;
        h ^= search(a + 32, -32, 31, (int)n - 25) + nested(-3, n);
    }
    printf("%u\n", h);
}
