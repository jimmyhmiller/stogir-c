#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define KEEP static __attribute__((noinline))
typedef struct { uint64_t word, tag; } record;

/* Narrow writes to either part must preserve the remaining bytes across
   joins, including when the two parts have the same initial value. */
KEEP record fields(uint64_t seed, uint32_t n, uint32_t mode)
{
    record r = {seed, seed};
    for (unsigned i = 0; i < n; ++i) {
        uint16_t h = (uint16_t)(seed + i);
        uint32_t w = (uint32_t)(seed >> 13) ^ i;
        if (mode & 1) memcpy(&r.word, &w, 4);
        if (mode & 2) memcpy((unsigned char *)&r.tag + 3, &h, 2);
        if (mode & 4) {
            ((unsigned char *)&r.word)[6] = (unsigned char)(h >> 2);
            memcpy((unsigned char *)&r.tag + 4, &w, 4);
        }
        r.word ^= r.tag;
        mode += 3;
    }
    return r;
}

KEEP uint64_t cross(uint64_t a, uint64_t b, uint32_t x)
{
    record r = {a, b};
    memcpy((unsigned char *)&r + 6, &x, 4);
    return r.word ^ (r.tag * 11);
}

KEEP void escape(record *p)
{
    ((unsigned char *)p)[3]++;
    p->tag += p->word;
}

KEEP uint64_t visible(uint64_t seed, uint32_t x)
{
    record r = {seed, x};
    memcpy(&r.word, &x, 4);
    escape(&r);
    return r.tag ^ r.word;
}

KEEP uint64_t ordered(uint64_t a, uint64_t b)
{
    volatile record r = {a, b};
    volatile unsigned char *p = (volatile unsigned char *)&r;
    p[0] = 0x70;
    uint64_t first = r.word;
    p[0] = 0xff;
    return r.word + r.tag + first;
}

KEEP double move_pair(float *p, const float *q, double *d, const double *s)
{
    p[-2] = q[-2] + q[0];
    p[-1] = q[-1] + q[1];
    d[-2] = s[-2] + s[0];
    d[-1] = s[-1] + s[1];
    return p[-2] * d[-1] - p[-1] * d[-2];
}

int main(void)
{
    uint64_t h = 0xfedcba9876543210ULL;
    for (uint32_t n = 0; n < 48; ++n) {
        record r = fields(h, n, n >> 1);
        h = 13 * cross(r.word, r.tag, (uint32_t)(h >> 14)) + visible(h, n);
        h ^= ordered(r.word, r.tag);
    }
    printf("%llu\n", (unsigned long long)h);
    float p[] = {2, 5, 9, 12, 13, 17};
    double d[] = {7, 3, 11, 6, -5, 4};
    for (int i = 0; i <= 2; ++i)
        printf("%.0f\n", move_pair(p + 2 + i, p + 2, d + 2 + i, d + 2));
}
