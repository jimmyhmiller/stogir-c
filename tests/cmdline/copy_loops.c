// A whole-loop copy requires consecutive, nonoverlapping source and
// destination ranges, even when a vector iteration alone would be safe.
typedef unsigned long Size;
typedef unsigned Word;

#if defined(OVERRIDE)
extern void *local_copy(void *, const void *, Size) __asm__("memcpy");
#elif defined(RENAME)
extern void *memcpy(void *, const void *, Size) __asm__("special_copy");
#endif
#if defined(VOLATILE)
#define ACCESS volatile
#else
#define ACCESS
#endif
#if defined(ALIAS)
#define DISTINCT
#else
#define DISTINCT restrict
#endif

__attribute__((noinline))
Size transfer(ACCESS Word *DISTINCT dst, const ACCESS Word *DISTINCT src, Size n) {
#if defined(FIXED)
    n = 8;
#endif
    Size i = 0;
    for (; i < n; ++i) {
#ifdef WRAP
        dst[i] = src[(unsigned char)(i + 240)];
#elif defined(SPARSE)
        dst[i] = src[2 * i];
#else
        dst[i] = src[i];
#endif
    }
    return i;
}

#ifdef RUN
int main(void) {
    static const Size large[] = {8191, 8192, 8193, 16385};
    static Word src[32770], dst[16387];
    for (Size i = 0; i < 32770; ++i) src[i] = 73 * i + 11;
#ifndef FIXED
    if (transfer(0, 0, 0) != 0) return 1;
#endif
    for (Size test = 0; test < 257 + sizeof large / sizeof *large; ++test) {
        Size len = test < 257 ? test : large[test - 257];
#ifdef FIXED
        Size n = 8;
#else
        Size n = len;
#endif
        for (Size i = 0; i < n + 2; ++i) dst[i] = ~0u;
        if (transfer(dst + 1, src, len) != n) return 2;
        if (dst[0] != ~0u || dst[n + 1] != ~0u) return 3;
        for (Size k = 0; k < n; ++k) {
#ifdef WRAP
            Size j = (k + 240) % 256;
#elif defined(SPARSE)
            Size j = k * 2;
#else
            Size j = k;
#endif
            if (dst[1 + k] != 73 * j + 11) return 4;
        }
    }
#ifdef ALIAS
    if (transfer(src + 1, src, 16385) != 16385) return 5;
    for (Size k = 1; k <= 16385; ++k)
        if (src[k] != 11) return 6;
#endif
    return 0;
}
#endif
