// Multiple call sites share one private loop for each literal mode.
// Wrapper estimates alone must never decide a mutable argument.
#include <stdio.h>
#include <stdint.h>

#define INLINE static inline __attribute__((always_inline))
#define KEEP __attribute__((noinline))
typedef enum { add, subtract, rotate } Mode;

#ifdef COLLIDE
static unsigned other(void) __asm__("mix.constprop.1");
static unsigned other(void) { return 71; }
#endif

#ifdef KEEP_MIX
KEEP
#endif
static uint32_t mix(const uint32_t *p, unsigned n, Mode mode, uint32_t h) {
    uint32_t a = 0, b = 1, c = 3;
    for (unsigned i = 0; i < n; ++i) {
        if (mode == add || (p[i] & 1u)) h += p[i];
        else h ^= p[i];
        if (mode == subtract) h -= i;
        if (mode == rotate) h = (h << 13) | (h >> 19);
        a += h ^ (c >> 11);
        b ^= a + (b << 3);
        c = c * 97 + b;
        h += b ^ c;
    }
    if (mode == add) h += a;
    if (mode == rotate) h ^= b;
    return h + c;
}

#ifdef DIRECT
#define apply mix
#else
#ifdef CHANGE_MODE
static volatile unsigned mask;
#endif
INLINE uint32_t apply(const uint32_t *p, unsigned n, Mode mode, uint32_t seed) {
#ifdef CHANGE_MODE
    mode = (Mode)((mode + mask) % 3);
#endif
    return mix(p, n, mode, seed);
}
#endif
#define WRAPPER(name, mode, seed) \
    KEEP uint32_t name(const uint32_t *p, unsigned n) { return apply(p, n, mode, seed); }
WRAPPER(a0, add, 23)
WRAPPER(a1, add, 47)
WRAPPER(s0, subtract, 23)
WRAPPER(s1, subtract, 47)
WRAPPER(r0, rotate, 23)
WRAPPER(r1, rotate, 47)

int main(void) {
    uint32_t p[93], h = 0;
    for (unsigned i = 0; i < 93; ++i) p[i] = i * 34567u ^ (i << 27);
    for (unsigned n = 0; n <= 93; ++n) {
#ifdef CHANGE_MODE
        mask = n % 3;
#endif
        h += a0(p, n) + s0(p, n) + r0(p, n);
        h ^= a1(p, n) + s1(p, n) + r1(p, n);
    }
#ifdef COLLIDE
    h += other();
#endif
    printf("%u\n", (unsigned)h);
    return 0;
}
