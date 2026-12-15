#include <stdint.h>
extern int printf(const char *, ...);

#define KEEP static __attribute__((noinline))

static inline uint16_t half(const unsigned char *p)
{
    uint16_t v;
    __builtin_memcpy(&v, p, 2);
    return v;
}

static inline uint32_t word(const unsigned char *p)
{
    uint32_t v;
    __builtin_memcpy(&v, p, 4);
    return v;
}

/* The inverted halves can share one unaligned load in either order. */
KEEP uint64_t big(const unsigned char *p)
{
    return ((uint64_t)__builtin_bswap32(word(p)) << 32) |
           __builtin_bswap32(word(p + 4));
}

KEEP uint64_t little(const unsigned char *p)
{
    return ((uint64_t)word(p + 4) << 32) | word(p);
}

KEEP uint32_t mixed(const unsigned char *p)
{
    return ((uint32_t)__builtin_bswap16(half(p)) << 16u) | ((unsigned)p[2] << 8) | p[3];
}

/* None of these has a single byte order over a complete word. */
KEEP uint64_t partial(const unsigned char *p)
{
    return ((uint64_t)(__builtin_bswap32(word(p)) & ~4u) << 32) |
           __builtin_bswap32(word(p + 4));
}

KEEP uint64_t overlap(const unsigned char *p)
{
    return ((uint64_t)word(p + 3) << 32) | word(p);
}

KEEP uint64_t order(const unsigned char *p)
{
    return ((uint64_t)__builtin_bswap32(word(p)) << 32) | word(p + 4);
}

KEEP uint64_t changed(unsigned char *p, unsigned char *q)
{
    uint64_t a = word(p);
    *q ^= 127;
    return a | ((uint64_t)word(p + 4) << 32);
}

int main(void)
{
    unsigned char p[72];
    for (unsigned i = 0; i < sizeof p; i++) p[i] = (unsigned char)(i * 181 + i / 3);
    uint64_t sum = 0;
    for (unsigned i = 0; i <= 64; i++) {
        unsigned char *v = p + i;
        sum = (sum ^ big(v)) * 41 + little(v);
        sum += mixed(v) + 37 * overlap(v);
        sum = 19 * sum + order(v) + 7 * partial(v);
        sum ^= changed(v, v + (i & 7));
    }
    printf("%llx\n", (unsigned long long)sum);
}
