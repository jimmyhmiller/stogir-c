/* Compatible machine words alone cannot authorize a C builtin. */
typedef unsigned long size_t;
extern int memcmp(const void *, const void *, long);
extern void *custom(void *, const void *, size_t) __asm__("memcpy");
extern void *memmove(void *, const void *, size_t) __attribute__((weak));
extern size_t strcspn(const volatile char *, const char *);
__attribute__((noinline)) void *memset(void *dst, int byte, size_t n) {
    return (char *)dst + ((n + byte) & 1);
}

int compare(void *p, void *q, long n) { return memcmp(p, q, n); }
void *renamed(void *p, void *q, size_t n) { return custom(p, q, n); }
void *move(void *p, void *q, size_t n) { return memmove(p, q, n); }
size_t span(const char *p, const char *q) { return strcspn(p, q); }
void *fill(void *p, int x, size_t n) { return memset(p, x, n); }
void *bounded(void *p, const void *q, size_t n) { return __builtin___memcpy_chk(p, q, n, 32); }
