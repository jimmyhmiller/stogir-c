#include <stdio.h>
#include <stdint.h>
#include <stddef.h>

typedef unsigned char v16 __attribute__((vector_size(16)));
typedef unsigned char byte;
#define OUTLINE __attribute__((noinline))

static OUTLINE size_t fill(byte *dst, size_t n)
{
    size_t i;
    for (i = 0; i < n; ++i)
        dst[i] = (byte)((i * 31 + 7) & 255);
    return i;
}

static OUTLINE int reverse(signed char *dst, int n)
{
    int i;
    for (i = 0; i < n; i++)
        dst[i] = 15 - 3 * i;
    return i;
}

static OUTLINE void alternate(byte *dst, unsigned n)
{
    for (unsigned i = 0; i < n; i++) dst[i] = (byte)~(128 * i);
}

static OUTLINE void tricky(byte *dst, size_t n)
{
    for (size_t i = 0; i < n; i++) dst[i] = (byte)(_Bool)(i & 255);
    for (size_t i = 0; i < n; i++) dst[i] += (byte)(i * i);
    for (size_t i = 3; i < n; i++) dst[i] = (byte)(dst[i] + i);
}

static OUTLINE void ordered(volatile byte *dst, size_t n)
{
    for (size_t i = 0; i < n; i++) dst[i] = (byte)(i * 9);
}

static unsigned digest(unsigned check, const byte *data, size_t n)
{
    for (size_t i = 0; i < n; i++) check = check * 65537u ^ data[i];
    return check;
}

int main(void)
{
    byte data[600] = {0};
    unsigned h = 0;
    const int counts[] = { -7, 0, 1, 15, 16, 63, 64, 65, 127, 128, 191, 256, 511 };
    for (unsigned k = 0; k < sizeof counts / sizeof *counts; k++) {
        int len = counts[k];
        size_t n = len < 0 ? 0 : (size_t)len;
        byte *p = data + k;
        h += fill(p, n);
        h = digest(h, data, sizeof data);
        h += reverse((signed char *)p, len);
        h = digest(h, data, sizeof data);
        alternate(p, n);
        h = digest(h, data, sizeof data);
        tricky(p, n);
        h = digest(h, data, sizeof data);
        ordered(p, n);
        h = digest(h, data, sizeof data);
    }
    v16 a = {255, 1, 200, 99, 128, 99, 101, 44, 0, 254, 128, 127, 65, 23, 198, 17};
    v16 b = a + a;
    printf("%08x %08x\n", h, digest(0, (const byte *)&b, sizeof b));
}
