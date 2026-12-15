extern int printf(const char *, ...);
#include <stdint.h>

#define KEEP static __attribute__((noinline))

/* The vector part of each loop steps several pointers. The original
   iteration count, scalar remainder and overlap rules still apply. */
KEEP unsigned indexed(unsigned *dst, const unsigned *src, unsigned i, unsigned end)
{
    for (; i < end; ++i) dst[i] = (src[i] + i) ^ 0x7b000000u;
    return i;
}

KEEP long post(unsigned *dst, const unsigned *src, long i, int end)
{
    do {
        dst[i] = ((unsigned)i ^ src[i]) + 0xffff10ffu;
        ++i;
    } while (i < end);
    return i;
}

KEEP void pairs(unsigned *dst, const unsigned *x, const unsigned *y, int first, int end)
{
    for (int i = first; i < end; ++i) dst[i] = x[i] + y[i];
}

/* Only equal low masks let both increments be added before masking. */
KEEP uint64_t masks(uint64_t x)
{
    uint64_t a = (((x + 1) & 255) + 12) & 65535;
    uint64_t b = (((x + 1) & 65535) + 12) & 65535;
    uint64_t c = (((x + 1) & 127) + 12) & 255;
    uint64_t d = (((x + 1) & 0x7fffffffffffffffull) + 12) & 0x7fffffffffffffffull;
    return (a << 32) ^ (b << 16) ^ c ^ d;
}

int main(void)
{
    unsigned a[288], sum = 0;
    uint64_t h = 0;
    for (int d = -17; d <= 17; ++d) {
        for (int n = -1; n <= 80; ++n) {
            for (unsigned k = 0; k < 288; ++k) a[k] = (k * 37511u + n) ^ sum;
            unsigned *src = a + 48;
            unsigned *dst = src + d;
            int start = (n & 3) + 1;
            sum += indexed(dst, src, start, n + 1);
            sum += post(src, dst, -start, n);
            pairs(dst, src, a + 192, start, n);
            for (int j = 0; j < 288; ++j) {
                sum = 33 * sum + a[j];
                h = h * 131 + masks(((uint64_t)a[j] << 32) + sum);
            }
        }
    }
    printf("%u %llu\n", sum, (unsigned long long)h);
}
