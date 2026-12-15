// A loop may keep a value in a register only while every other access
// misses its bytes. The first store must still be conditional on entry.
extern int printf(const char *, ...);
#define KEEP static __attribute__((noinline))
typedef unsigned long U;

KEEP void fields(U *p, unsigned n)
{
    for (unsigned i = 0; i < n; ++i) {
        p[0] += p[2] + i;
        p[1] = 17 * p[1] + p[0];
    }
}

KEEP void branch(U *p, unsigned n)
{
    for (unsigned i = 0; i < n; ++i) {
        U x = p[0];
        if (x & 1) x = 3 * x + 1;
        else x /= 2;
        p[0] = x + i;
    }
}

KEEP void sometimes(U *p, unsigned n, unsigned mask)
{
    for (unsigned i = 0; i < n; ++i)
        if (mask & (1u << i)) *p = i * 57;
}

KEEP void escape(U *p, unsigned n, unsigned end)
{
    for (unsigned i = 0; i < n; ++i) {
        if (i == end) return;
        *p = *p * 17 + i;
    }
}

KEEP U see(U *p) { return *p; }
KEEP U observer(U *p, unsigned n)
{
    U h = 7;
    for (unsigned i = 0; i < n; ++i) {
        *p = h + i;
        h = h * 31 + see(p);
    }
    return h;
}

KEEP U part(U *p, unsigned char *q, unsigned n)
{
    U h = 5;
    for (unsigned i = 0; i < n; ++i) {
        h = h * 19 + q[i];
        *p += h;
    }
    return h;
}

KEEP U change(U *p, U *q, unsigned n)
{
    for (unsigned i = 0; i < n; ++i) {
        p[0] += i;
        q[i] = i + 7;
    }
    return p[0];
}

int main(void)
{
    fields(0, 0);
    branch(0, 0);
    escape(0, 5, 0);
    sometimes(0, 16, 0);
    U h = 123;
    for (unsigned n = 0; n <= 23; ++n) {
        U a[32];
        for (unsigned j = 0; j < 32; ++j) a[j] = 13 * j + n;
        fields(a, n);
        branch(a + 2, n);
        for (unsigned i = 0; i <= n; ++i) {
            sometimes(a + 3, n, 1u << i);
            escape(a + 4, n, i);
            h = h * 37 + observer(a + 5, n);
            h = h * 37 + part(a + 3, (unsigned char *)a + i, n);
            h = h * 37 + change(a + i, a, n);
            for (unsigned j = 0; j < 32; ++j) h = h * 37 + a[j];
        }
    }
    printf("%lu\n", h);
}
