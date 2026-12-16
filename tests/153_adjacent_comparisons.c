// Compare neighboring bytes in decreasing index order. The second
// byte can lie on an inaccessible page, or be far away after wrap.
#define _GNU_SOURCE
#include <limits.h>
#include <stdio.h>
#include <sys/mman.h>
#include <unistd.h>

typedef unsigned char byte;
#define KEEP static __attribute__((noinline))

KEEP int different(const byte *p, int i, byte a, byte b)
{
    return p[i] != a || p[i - 1] != b;
}

KEEP int equal(const byte *p, unsigned i, byte a, byte b)
{
    return a == p[i] && b == p[i - 1];
}

KEEP int fixed(const byte *p, long i)
{
    return p[i] == 255 && p[i - 1] == 0;
}

KEEP int independent(const byte *p, const byte *q, int i, byte a, byte b)
{
    return p[i] != a || q[i - 1] != b;
}

KEEP int observed(const byte *p, int i, byte a, byte b, int *n)
{
    return p[i] == a && p[i - 1] == (++*n, b);
}

KEEP int changed(const byte *p, int i, byte a, byte b)
{
    return p[i] != a || p[(unsigned char)(i - 1)] != b;
}

int main(void)
{
    int page = (int)sysconf(_SC_PAGESIZE);
    byte *base = mmap(NULL, 3 * page, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (base == MAP_FAILED) return 1;
    byte *p = base + page;
    if (mprotect(p, page, PROT_READ | PROT_WRITE)) return 2;
    p[0] = 47;
    // Each first load is valid, each second load would fault.
    if (!different(p, 0, 0, 0) || !different(p + 1, -1, 0, 0)) return 3;
    if (!different(base, page, 0, 0) || equal(base, page, 0, 0)) return 4;
    if (equal(p, 0, 0, 0)) return 5;
    for (int j = 0; j < page; ++j) p[j] = (byte)(j * 29 + (j >> 4));
    p[page - 2] = 0;
    p[page - 1] = 255;
    for (int j = 1; j < page; ++j) {
        byte a = p[j], b = p[j - 1];
        for (int k = 0; k < 4; ++k) {
            byte x = a ^ (k & 1), y = b ^ (k >> 1);
            if (different(p, j, x, y) != (k != 0)) return 6;
            if (equal(p, j, x, y) != (k == 0)) return 7;
            if (fixed(p, j) != (a == 255 && b == 0)) return 8;
            int n = 0;
            if (observed(p, j, x, y, &n) != (k == 0) || n != (a == x)) return 9;
        }
    }
    if (!independent(p, p + 1, 2, p[2], p[1])) return 10;
    if (changed(p, 257, p[257], p[0])) return 11;
    if (different(p + 1, 0, p[1], p[0])) return 12;
    if (different(p + 2, -1, p[1], p[0])) return 13;
    if (munmap(base, 3 * page)) return 14;
#if __SIZEOF_POINTER__ > 4
    size_t span = (size_t)UINT_MAX + 1;
    p = mmap(NULL, span + page, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (p == MAP_FAILED || mprotect(p, page, PROT_READ | PROT_WRITE) ||
        mprotect(p + span, page, PROT_READ | PROT_WRITE)) return 15;
    p[1] = 23;
    p[0] = 45;
    // Place the base one byte past a valid but different predecessor.
    // The wrapped index must reach the far end of the mapping.
    p[span] = 88;
    if (!equal(p + 1, 0, 23, 88) || equal(p + 1, 0, 23, 45)) return 16;
    if (munmap(p, span + page)) return 17;
#endif
    puts("ok");
    return 0;
}
