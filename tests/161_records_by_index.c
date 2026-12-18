// Records found by a counter: 64 bits wide or 32, signed or not, up or down,
// used for something else as well, left early, or going round past zero.
#include <stdio.h>

#define KEEP __attribute__((noinline))

typedef struct { unsigned a; unsigned short b; unsigned char c; long d; unsigned long e[3]; } record;

static record rows[40];

KEEP unsigned long sum_int(record *r, int n, unsigned long x)
{ for (int i = 0; i < n; i++) { r[i].a += 3; r[i].b++; x += r[i].e[1] + i; } return x; }

KEEP long find_unsigned(record *r, unsigned n, int c)
{ for (unsigned i = 0; i < n; i++) { r[i].d += 4; if (r[i].c == c) return i; } return -1; }

KEEP int find_down(record *r, int n, int c)
{ for (int i = n - 1; i >= 0; i--) { r[i].a += 3; if (r[i].c == c) return i; } return n; }

KEEP unsigned down_unsigned(record *r, unsigned n, unsigned x)
{ for (unsigned i = n; i-- > 0;) x = x * 5 + r[i].a + i; return x; }

KEEP unsigned long by_three(record *r, unsigned from, unsigned to, unsigned long x)
{ for (unsigned i = from; i < to; i += 3) { x ^= r[i].e[2]; r[i].e[0] = x + i; } return x; }

// The counter goes past 2^32 and starts again, and each record is found by what it is then.
KEEP unsigned long around(record *r, unsigned i, unsigned stop, unsigned long x)
{ for (; i != stop; i++) x = x * 3 + r[i & 31].a + i; return x; }

KEEP unsigned long around_far(const char *base, unsigned i, unsigned stop, unsigned long x)
{ for (; i != stop; i++) x = x * 3 + (unsigned long)(base + i * 48ul) ; return x - (unsigned long)base; }

KEEP unsigned long around_up(unsigned i, unsigned n, unsigned long x)
{ unsigned k = 0; do { x = x * 7 + i * 48ul; i += 5; } while (++k < n); return x; }

KEEP unsigned long around_signed(int i, int n, unsigned long x)
{ for (int k = 0; k < n; k++) { x = x * 7 + (unsigned long)((long)i * 48); i = (int)((unsigned)i - 9u); } return x; }

KEEP void narrow_add(unsigned short *p, long n, int x)
{ for (long i = 0; i < n; i++) p[i] += x; }

KEEP long two_steps(record *r, long n, long m)
{ long x = 0; for (long i = 0, j = m; i < n; i++, j--) { r[i].d += r[j].a; x += i * 24 + j * 40; } return x; }

KEEP long nested(record *r, int n, int m)
{ long x = 0; for (int i = 0; i < n; i++) for (int j = 0; j < m; j++) { r[i * 4 + j].d ^= x; x += r[j * 2 + i].a + i * j; } return x; }

static unsigned long all(void)
{
    unsigned long h = 0;
    for (int i = 0; i < 40; i++) h = h * 31 + rows[i].a + rows[i].b * 3ul + rows[i].c + rows[i].d + rows[i].e[0] + rows[i].e[1];
    return h;
}

int main(int argc, char **argv)
{
    (void)argv;
    for (int i = 0; i < 40; i++)
        rows[i] = (record){ i * 7u, (unsigned short)(i * 999), (unsigned char)(i * 5), i * -3L, { i, i * 11ul, ~0ul / (i + 1) } };
    unsigned short words[33];
    for (int i = 0; i < 33; i++) words[i] = (unsigned short)(i * 2500);
    for (int n = -1; n < 24; n += argc) {
        printf("%d: %lx", n, sum_int(rows, n, 5));
        if (n >= 0) {
            printf(" %ld %x %lx", find_unsigned(rows, n, n * 3), down_unsigned(rows, n, 9), by_three(rows, n / 2, n, 77));
            printf(" %lx", two_steps(rows, n, 39));
            narrow_add(words, n, n * 1234);
        }
        printf(" %d", find_down(rows, n, n * 2));
        printf(" %lx %lx", around(rows, 4294967290u + n, 40, 1), around_up(4294967200u, n + 2, 1));
        printf(" %lx", around_signed(-2147483600 + n, n, 3));
        printf(" %lx %lx\n", nested(rows, n / 3, n / 4), all());
    }
    printf("%d\n", around_far((const char *)rows, 4294967290u, 4, 0) == around_far((const char *)rows, 4294967290u, 4, 0));
    unsigned h = 0;
    for (int i = 0; i < 33; i++) h = h * 31 + words[i];
    printf("%x\n", h);
    return 0;
}
