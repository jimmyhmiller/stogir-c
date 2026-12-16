// Integer-to-float conversion must round before multiplying. An output
// may alias either the current weight or one in a later iteration.
#define _GNU_SOURCE
#if __STDC_HOSTED__
#include <sys/mman.h>
#include <unistd.h>
#endif
extern int puts(const char *);
#define KEEP __attribute__((noinline))

KEEP void weight(const int *x, const float *w, float *out, unsigned n)
{
    for (unsigned i = 0; i < n; i++) out[i] = x[i] * w[i];
}

KEEP void offset(const int *x, const float *w, float *out, unsigned n, unsigned k)
{
    for (unsigned i = 0; i < n; i++) out[i] = x[i + k] * w[i];
}

KEEP unsigned two_indices(const int *x, const float *w, float *out,
                          unsigned k, unsigned i, unsigned j, unsigned n)
{
    for (; j < n; ++i, ++j) out[i] = x[k + i] * w[j];
    return i;
}

KEEP void observed(const volatile int *x, const float *w, float *out, unsigned n)
{
    for (unsigned i = 0; i < n; i++) out[i] = x[i] * w[i];
}

KEEP void strided(const int *x, const float *w, float *out, unsigned n)
{
    for (unsigned i = 0; i < n; i++) out[i] = x[i] * w[2 * i];
}

static KEEP unsigned reference(const volatile int *x, const volatile float *w,
                               volatile float *out, unsigned k, unsigned i,
                               unsigned j, unsigned n)
{
    for (; j < n; ++i, ++j) out[i] = x[k + i] * w[j];
    return i;
}

static int equal(const float *a, const float *b, int n)
{
    for (int i = 0; i < n; ++i) {
        unsigned u, v;
        __builtin_memcpy(&u, a + i, 4);
        __builtin_memcpy(&v, b + i, 4);
        if (u != v) return 0;
    }
    return 1;
}

int main(void)
{
    int x[180];
    float a[240], b[240];
    weight(0, 0, 0, 0);
    for (int i = 0; i < 180; ++i) x[i] = (int)(0x80000000u + 0x13277493u * i);
    for (unsigned n = 0; n < 100; ++n) {
        for (int i = 0; i < 240; ++i) a[i] = b[i] = (i - 104) * 0x1.33p-12f;
        weight(x + 1, a, a + 123, n);
        reference(x + 1, b, b + 123, 0, 0, 0, n);
        if (!equal(a, b, 240)) return 1;
        offset(x, a, a + 123, n, n % 19);
        reference(x, b, b + 123, n % 19, 0, 0, n);
        if (!equal(a, b, 240)) return 2;
        unsigned u = two_indices(x, a, a + 123, 4, 7, 9, n);
        unsigned v = reference(x, b, b + 123, 4, 7, 9, n);
        if (!equal(a, b, 240) || u != v) return 3;
        // The effective starting subscript wraps before the first read.
        u = two_indices(x, a, a + 123, ~2u, 6, 2, n);
        v = reference(x, b, b + 123, ~2u, 6, 2, n);
        if (!equal(a, b, 240) || u != v) return 4;
    }
    for (int i = 0; i < 180; ++i) x[i] = i % 3 ? -1 : 2;
    for (int d = -12; d <= 12; ++d) {
        for (int i = 0; i < 240; ++i) a[i] = b[i] = (i - 41) * 0.25f;
        weight(x, a + 20, a + 20 + d, 143);
        reference(x, b + 20, b + 20 + d, 0, 0, 0, 143);
        if (!equal(a, b, 240)) return 5;
    }
#if __STDC_HOSTED__ && __SIZEOF_POINTER__ == 8
    // A prefix that straddles 2^32 must jump back to the first page.
    unsigned long size = 1ul << 34, page = (unsigned long)sysconf(_SC_PAGESIZE);
    int *p = mmap(0, size, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (p == MAP_FAILED) return 6;
    if (mprotect(p, page, PROT_READ | PROT_WRITE) ||
        mprotect((char *)p + size - page, page, PROT_READ | PROT_WRITE)) return 7;
    for (unsigned i = 0; i < 64; ++i) {
        p[i] = i + 1;
        p[~i] = -3 - (int)i;
    }
    for (unsigned k = 1; k <= 40; ++k) {
        offset(p, a, a + 123, 40, 0u - k);
        reference(p, b, b + 123, 0u - k, 0, 0, 40);
        if (!equal(a, b, 240)) return 8;
    }
    if (munmap(p, size)) return 9;
#endif
    puts("ok");
    return 0;
}
