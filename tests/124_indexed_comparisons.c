// Equality tests can use a narrow indexed load against a loop-carried
// value if every definition, including on the backedges, fits.
extern int printf(const char *, ...);
typedef unsigned long U;
typedef unsigned char Byte;
typedef unsigned short Half;
#define KEEP static __attribute__((noinline))

KEEP U run(const Byte *p, const Half *q, int n)
{
    unsigned a = p[0], b = q[0];
    U h = 19;
    for (int i = 1; i < n; ++i) {
        if (a == p[i]) {
            h += 5;
            a = p[i-1];
        } else if (q[i] != b) {
            if (p[i] & 1) a = p[i+1];
            b = q[i-1];
        } else {
            b = 65535;
            a = 255;
        }
        h = 31*h + a + b;
    }
    return h;
}

KEEP U out_of_range(const Byte *p, int n)
{
    unsigned a = p[0];
    U h = 1;
    for (int i = 0; i < n; ++i) {
        if (p[i] == a) h = 3*h + 1;
        else h *= 5;
        if (i & 1) a = p[i];
        else if (i & 2) a = 256;
        else a = (signed char)p[i];
    }
    return h;
}

KEEP U first(const unsigned *a, const U *b, int n, unsigned x, U y)
{
    for (int i = 0; i < n; ++i) {
        if (a[i] == x) return 2*i;
        if (y == b[i]) return 2*i+1;
    }
    return 2*n;
}

KEEP U reverse(const unsigned *end, long i, U x)
{
    return end[-i-1] + x + ((0UL - x) << 3);
}

int main(void)
{
    Byte p[257];
    Half q[257];
    unsigned a[257];
    U b[257], h = 17;
    for (int i = 0; i < 257; ++i) {
        p[i] = (i % 5 == 0) ? 0 : (i % 3 == 0) ? 255 : i;
        q[i] = (i & 4) ? 65535 : i * 5141;
        a[i] = i * 0xfeedbeefU;
        b[i] = ((U)a[i] << 32) | q[i];
    }
    for (int i = 1; i < 257; ++i) {
        h = h * 31 + run(p, q, i);
        h = h * 31 + out_of_range(p, i);
        h = h * 31 + first(a, b, i, a[257-i], b[i/2]);
        h = h * 31 + reverse(a + 257, i, h);
    }
    printf("%lu\n", h);
}
