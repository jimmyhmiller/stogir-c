// Remove matching extensions for equality only. The sign bit still
// matters when one operand is signed and the other is unsigned.
extern int printf(const char *, ...);
#define KEEP static __attribute__((noinline))

struct pair { signed char c; short s; unsigned short u; };

KEEP int find(const struct pair *a, int n, short s)
{
    for (int i = 0; i < n; ++i)
        if ((long)a[i].s == (long)s) return i;
    return n;
}

KEEP int compare(const struct pair *a, const struct pair *b)
{
    return (a->c == b->c) + 2 * (a->u != b->u) + 4 * (a->s == b->u)
         + 8 * (a->c == b->s) + 16 * (a->s < b->s) + 32 * (a->u < b->u);
}

int main(void)
{
    unsigned long h = 13;
    struct pair a[128];
    for (int i = 0; i < 128; ++i) {
        int v = i * 1025 - 32768;
        a[i] = (struct pair){v, v, v};
    }
    for (int i = 0; i < 128; ++i) {
        h = 31 * h + find(a, 128, a[i].s);
        h = 31 * h + find(a, 128, 1 + a[i].s);
        for (int j = 0; j < 128; ++j)
            h = 31 * h + compare(a + i, a + j);
    }
    printf("%lu\n", h);
}
