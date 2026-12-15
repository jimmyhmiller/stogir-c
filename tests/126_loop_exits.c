// Repeated end tests, two ways around each loop, and an exit leading
// to another loop at the same depth. Keep work on both exit edges.
extern int printf(const char *, ...);
#define KEEP static __attribute__((noinline))
typedef unsigned long U;

KEEP U search(const unsigned char *p, int i, int j, int k)
{
    U h = 13;
    for (;;) {
        while (i <= j) {
            int d = p[i] - k;
            if (d == 0) {
                h = h * 31 + i++;
                continue;
            }
            if (d > 0) break;
            ++i;
        }
        while (i <= j) {
            int d = p[j] - k;
            if (d == 0) {
                h = h * 37 + j--;
                continue;
            }
            if (d < 0) break;
            --j;
        }
        if (i > j) return h + i;
        h = h * 41 + p[i++] + p[j--];
    }
}

KEEP U change(const unsigned *p, unsigned n, unsigned limit)
{
    U h = 3;
    unsigned i = 0;
    while (i < n) {
        unsigned x = p[i++];
        if (x & 7) {
            h = h * 31 + x;
            continue;
        }
        if (x > limit) return h;
        h ^= x;
    }
    while (i > 0) {
        unsigned x = p[--i];
        if (x & 2) continue;
        h += x;
    }
    return h;
}

int main(void)
{
    unsigned char p[257];
    unsigned a[257];
    U h = 13;
    for (int i = 0; i < 257; ++i) {
        a[i] = i * 0xc065c8bfU;
        p[i] = ((a[i] >> 11) ^ a[i]) & 7;
    }
    for (unsigned n = 0; n < 258; ++n) {
        for (int k = -1; k <= 8; ++k)
            h = 31 * h + search(p, 0, (int)n - 1, k);
        h = 31 * h + change(a, n, (n & 1) ? ~0U : (unsigned)h);
    }
    printf("%lu\n", h);
}
