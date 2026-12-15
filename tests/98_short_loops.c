extern int printf(const char *, ...);
#include <stdint.h>

#define KEEP static __attribute__((noinline))

KEEP unsigned suffix(const unsigned *p, unsigned long n, unsigned x)
{
    if (n > 2) { p += n - 2; n = 2; }
    for (unsigned long i = 0; i < n; ++i) x = p[i] + (x << 17);
    return x;
}

/* Two loop-carried values. The last one returned was computed before
   the last read. The initial value also matters for short inputs. */
KEEP uint64_t previous(const unsigned *p, unsigned long n, unsigned x, unsigned y)
{
    if (n > 3) n = 3;
    for (unsigned long i = 0; i < n; ++i) {
        unsigned old = x;
        x = y ^ (p[i] + x);
        y = old;
    }
    return ((uint64_t)y << 32) + x;
}

KEEP unsigned pair(const unsigned char *p, const unsigned *q, unsigned long n)
{
    if (n > 4) n = 4;
    unsigned sum = 13;
    for (unsigned long i = 0; i < n; ++i) sum = sum * 17u + p[i] * q[i];
    return sum;
}

KEEP unsigned keep_writes(volatile unsigned *p, unsigned long n)
{
    if (n > 2) n = 2;
    unsigned x = 0;
    for (unsigned long i = 0; i < n; ++i) x += p[i]++;
    return x;
}

int main(void)
{
    unsigned words[513], results[4] = {3, 1, 4, 1};
    unsigned char bytes[513];
    for (unsigned i = 0; i < 513; ++i) {
        words[i] = (i * 0xb6491u) ^ 0x80008133u;
        bytes[i] = (unsigned char)(i * 173);
    }
    for (unsigned i = 0; i <= 513; ++i) {
        const unsigned *p = words + 513 - i;
        unsigned char *b = bytes + 513 - i;
        results[0] ^= suffix(p, i, results[1]);
        uint64_t v = previous(p, i, results[0], results[2]);
        results[1] += (unsigned)(v >> 32);
        results[2] += (unsigned)v;
        results[3] += pair(b, p, i);
        results[3] ^= keep_writes(words, i);
    }
    printf("%u %u %u %u %u %u\n", results[0], results[1], results[2], results[3], words[0], words[1]);
}
