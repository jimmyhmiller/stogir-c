// End every array immediately before an unreadable page. No wide
// access may reach a missing lane, including the last partial group.
#define _DEFAULT_SOURCE 1
#define _DARWIN_C_SOURCE 1
#include <stdio.h>
#include <sys/mman.h>
#include <unistd.h>
#define KEEP static __attribute__((noinline))
typedef unsigned U;

KEEP void update(U *c, const U *a, const U *b, U n, U p)
{
    for (U j = 0; j < n; ++j)
        for (U k = 0; k < p; ++k)
            c[j] += a[k] * b[k*n+j];
}

KEEP void halfwords(U *c, const short *a, const short *b, U n, U p)
{
    for (U j = 0; j < n; ++j) {
        c[j] = 0;
        for (U k = 0; k < p; ++k)
            c[j] += a[k] * b[k*n+j];
    }
}

// The difference between successive addresses is not constant.
KEEP void quadratic(U *c, const U *a, const U *b, unsigned long n, unsigned long p)
{
    for (unsigned long j = 0; j < n; ++j) {
        c[j] = 17;
        for (unsigned long k = 0; k < p; ++k)
            c[j] += a[k] * b[k*k*n+j];
    }
}

int main(void)
{
    long page = sysconf(_SC_PAGESIZE);
    if (page < 4096) return 1;
    unsigned char *mem = mmap(0, 6*page, PROT_NONE,
                              MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (mem == MAP_FAILED) return 2;
    for (int i = 0; i < 6; i += 2)
        if (mprotect(mem + i*page, page, PROT_READ | PROT_WRITE)) return 3;
    U h = 37;
    for (U n = 0; n <= 37; ++n) {
        U *c = (U *)(mem + page) - n;
        for (U p = 0; p <= 5; ++p) {
            U *a = (U *)(mem + 3*page) - p;
            U *b = (U *)(mem + 5*page) - n*p;
            for (U j = 0; j < n; ++j) c[j] = j + 7;
            for (U k = 0; k < p; ++k) a[k] = k + 11;
            for (U i = 0; i < n*p; ++i) b[i] = 101*i + 41;
            update(c, a, b, n, p);
            for (U j = 0; j < n; ++j) h = 73*h + c[j];

            U rows = p ? (p-1)*(p-1) + 1 : 0;
            b = (U *)(mem + 5*page) - n*rows;
            for (U i = 0; i < n*rows; ++i) b[i] = 31*i + 73;
            quadratic(c, a, b, n, p);
            for (U j = 0; j < n; ++j) h = 73*h + c[j];

            short *x = (short *)(mem + 3*page) - p;
            short *y = (short *)(mem + 5*page) - n*p;
            for (U k = 0; k < p; ++k) x[k] = (int)k - 9;
            for (U i = 0; i < n*p; ++i) y[i] = (int)(13*i) - 5;
            halfwords(c, x, y, n, p);
            for (U j = 0; j < n; ++j) h = 73*h + c[j];
        }
    }
    if (munmap(mem, 6*page)) return 4;
    printf("%u\n", h);
}
