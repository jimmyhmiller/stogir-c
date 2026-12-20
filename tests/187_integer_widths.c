/* Check wrapping at the assignment, full-width uses of the promoted
   expression and the C ABI. The iteration count stays a 64-bit integer. */
#include <stdint.h>
#include <stdio.h>

#define ACCUMULATE(bits) \
    __attribute__((noinline)) uint##bits##_t accumulate##bits( \
        uint64_t n, uint##bits##_t a, uint##bits##_t step) { \
        for (uint64_t i = 0; i < n; ++i) a += step; \
        return a; \
    }

ACCUMULATE(8)
ACCUMULATE(16)
ACCUMULATE(32)

/* Boolean conversion observes the full promoted expression. Neither a
   low-bit mask on an even value nor a wrapping increment is equivalent. */
__attribute__((noinline)) _Bool parity(_Bool flag, unsigned word, unsigned n) {
    for (unsigned i = 0; i < n; ++i)
        flag ^= (word >> (i & 31)) & 1;
    return flag;
}

__attribute__((noinline)) static unsigned bits(_Bool a, _Bool b, unsigned n) {
    unsigned v = (a += b);
    v = v * 2 + (a -= n & 1);
    v = v * 2 + (a *= n != 0);
    v = v * 2 + (a |= n == 0);
    v = v * 2 + (a ^= 1 & (n >> 1));
    return v * 2 + (a &= n);
}

__attribute__((noinline)) static unsigned updates(_Bool initial, unsigned n) {
    _Bool b = initial;
    unsigned v = b++;
    v = v * 2 + b;
    v = v * 2 + ++b;
    v = v * 2 + b--;
    v = v * 2 + --b;
    v = v * 2 + (b = n);
    v = v * 2 + (b += n);
    v = v * 2 + (b *= n);
    v = v * 2 + (b -= n);
    v = v * 2 + (b ^= n);
    v = v * 2 + (b <<= (n & 7));
    v = v * 2 + (b |= n);
    v = v * 2 + (b &= n);
    return v * 2 + b;
}

__attribute__((noinline)) unsigned promoted(uint8_t x, uint16_t y, unsigned n) {
    unsigned full = (x + 1) >> 1;
    uint8_t byte = x + 1;
    uint16_t half = y + 1;
    unsigned wide = (y + 1) >> 1;
    /* The divisor and shift count must survive the integer promotions. */
    x /= 256;
    y >>= 16;
    byte <<= n & 15;
    half %= 65536;
    return (full << 24) ^ (wide << 8) ^ (x + y + byte + half);
}

__attribute__((noinline)) uint64_t mixed(uint32_t n, uint64_t initial, uint32_t step) {
    uint64_t a = initial, b = initial, full = 0;
    uint32_t low = initial;
    for (uint32_t i = 0; i < n; ++i) {
        a = (uint32_t)(a + step);
        b = (uint64_t)(uint32_t)b + step;
        full += (uint64_t)low + step;
        low += step;
    }
    return a + 3 * b + 5 * full + 7 * (uint64_t)low;
}

__attribute__((noinline)) static void change(uint16_t *p) { *p -= 9; }

__attribute__((noinline)) static unsigned edges(uint8_t x, uint16_t y, unsigned n) {
    volatile uint8_t byte = x;
    uint16_t z = y;
    uint8_t old = x++;
    for (unsigned i = 0; i < n; ++i) {
        if (x & 1) x *= 3;
        else x += 257;
        byte += x;
        if (x < old) change(&y);
        z -= x;
        z ^= byte;
        old = x;
    }
    return y + (z << 8) + byte + old;
}

#ifdef __SIZEOF_INT128__
__attribute__((noinline)) static unsigned truth(unsigned __int128 x, __int128 y) {
    _Bool flag = x;
    unsigned v = flag;
    v = v * 2 + (_Bool)y;
    v = v * 2 + (flag = x - y);
    v = v * 2 + (flag += x);
    v = v * 2 + (flag ^= y);
    return v * 2 + flag;
}

__attribute__((noinline)) static unsigned shifts(unsigned x, unsigned __int128 n) {
    volatile unsigned stored = x;
    unsigned left = x << n;
    stored >>= n;
    x <<= n;
    return x + stored + left;
}
#endif

int main(void) {
    uint64_t result = 0;
    for (unsigned i = 0; i < 65536; ++i) {
        unsigned n = i & 31;
        uint32_t step = i * 0x9e3779b9u;
        uint64_t seed = ((uint64_t)i << 48) | (UINT32_MAX - i);
        result += accumulate8(n, i, step);
        result += accumulate16(n, i, step);
        result += accumulate32(n, i, step);
        result += parity(i & 1, step, n);
        result += bits(i & 1, (i >> 1) & 1, n);
        result += updates(i & 1, i);
        result += updates(i & 1, UINT32_MAX - i);
        result += promoted(i, i, n);
        result += mixed(n, seed, step);
        result += edges(i, i, n);
#ifdef __SIZEOF_INT128__
        result += shifts(step, n);
        result += truth((unsigned __int128)i << 91, -((__int128)n << 68));
#endif
    }
    printf("%llu\n", (unsigned long long)result);
    return 0;
}
