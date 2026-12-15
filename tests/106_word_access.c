// Values cross both 32 and 64 bit boundaries. Some uses only see
// the low word, others must retain all of a sign extension.
extern int printf(const char *, ...);
#define KEEP static __attribute__((noinline))

KEEP unsigned long long consume(unsigned x, int a, int b, unsigned *out)
{
    unsigned n = (unsigned)a - (unsigned)b;
    *out = n;
    return (x >> (n & 31)) + (unsigned long long)(a >> (n & 31)) * 13;
}

KEEP unsigned long long high(unsigned x, int a, int b)
{
    unsigned long long n = (unsigned long long)a - b;
    return (n >> 32) ^ (x >> (n & 31)) ^
           ((unsigned long long)a >> (n & 63)) ^ ((unsigned long long)x << (n & 63));
}

KEEP long long fetch(const signed char *a, const short *b, const int *c,
                     int i, unsigned j)
{
    return a[i] * 31LL + b[i] * 7LL + c[i] * 13LL +
           a[j] * 11LL + b[j] * 37LL + c[j] * 19LL;
}

struct cell { long long x, y; };
KEEP long long lookup(const struct cell *p, unsigned long long i, unsigned long long n)
{
    return i - 1 < n ? p[i - 1].y : -1;
}

int main(void)
{
    signed char a[129];
    short b[129];
    int c[129];
    struct cell t[129];
    unsigned x = 27, saved;
    unsigned long long h = 0;
    for (unsigned i = 0; i < 129; ++i) {
        x = x * 1664525u + 1013904223u;
        a[i] = (signed char)x;
        b[i] = (short)(x >> 8);
        c[i] = (int)x;
        t[i].x = b[i];
        t[i].y = c[i];
    }
    for (int i = -64; i <= 64; ++i) {
        h = 127 * h + fetch(a + 64, b + 64, c + 64, i, (unsigned)(i + 64) / 2);
        for (int j = 0; j < 129; ++j) {
            h = 131 * h + consume(x, c[i + 64], c[j], &saved);
            h = 397 * h + high(saved, c[i + 64], c[j]);
            h += lookup(t, j + i, 129);
            x = saved ^ (unsigned)(h >> 32);
        }
    }
    printf("%llu\n", h);
}
