#include <stdint.h>
#define KEEP __attribute__((noinline))
typedef uint64_t U;

KEEP U terms(unsigned n, const unsigned *p, unsigned *rest)
{
    U x = 0;
    while (n--) x += (U)*p++ << 2;
    *rest = n;
    return x;
}

KEEP U indices(uint64_t n, const unsigned *p, uint64_t *rest)
{
    U x = 0;
    while (n--) x = 11 * x + p[n];
    *rest = n;
    return x;
}

KEEP U odd(unsigned n, const unsigned *p, unsigned *rest)
{
    U x = 0;
    while (n--) {
        unsigned v = *p++;
        if (!(v & 1)) continue;
        x += v + n;
    }
    *rest = n;
    return x;
}

KEEP U intersect(unsigned n, const unsigned *p, unsigned *rest)
{
    U x = 0;
    while (n--) {
        if (*p < 32) break;
        x += *p++;
    }
    *rest = n;
    return x;
}

KEEP unsigned reset(unsigned n)
{
    unsigned k = 0;
    while (n--) {
        n = 0;
        ++k;
    }
    return k;
}

KEEP unsigned through_alias(unsigned n)
{
    unsigned *q = &n;
    unsigned k = 0;
    while (n--) {
        *q = 0;
        ++k;
    }
    return k;
}

KEEP U changing(unsigned n, const unsigned *p)
{
    U x = 0;
    while (n--) x += (U)*p++ << (n & 7);
    return x;
}

KEEP U before(unsigned n)
{
    U x = 0;
    while (--n) x += n;
    return x;
}

int main(void)
{
    unsigned data[263], rest;
    uint64_t left;
    for (unsigned i = 0; i < 263; ++i) data[i] = i % 11 ? i * 234567891u : i;
    for (unsigned n = 0; n <= 256; ++n) {
        const unsigned *p = data + (n & 7);
        U sum = 0, hash = 0, selected = 0, prefix = 0, bits = 0;
        unsigned cut = n;
        for (unsigned j = 0; j < n; ++j) {
            unsigned v = p[j];
            sum += (U)v * 4;
            hash = 11 * hash + p[n-1-j];
            if (v & 1) selected += v + (n-1-j);
            if (v < 32 && cut == n) cut = j;
            if (j < cut) prefix += v;
            bits += (U)v << ((n-1-j) & 7);
        }
        if (terms(n, p, &rest) != sum || rest != ~0u) return 1;
        if (indices(n, p, &left) != hash || left != ~(U)0) return 2;
        if (odd(n, p, &rest) != selected || rest != ~0u) return 3;
        if (intersect(n, p, &rest) != prefix || rest != n-cut-1) return 4;
        if (reset(n) != (n != 0) || through_alias(n) != (n != 0)) return 5;
        if (changing(n, p) != bits) return 6;
        if (before(n + 1) != n * (n + 1) / 2) return 7;
    }
    return 0;
}
