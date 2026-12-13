#include <stddef.h>
#include <stdio.h>
#define INLINE static inline __attribute__((always_inline))
INLINE int fits(char *dst, const char *src) {
    size_t capacity = __builtin_object_size(dst, 1);
    size_t count = __builtin_strlen(src) + 1;
    if (__builtin_constant_p(capacity < count))
        return capacity < count;
    return -1;
}
INLINE int check(char *p, const char *q) { return fits(p, q); }
static const char string[12] = "abcd";
static const char sparse[18] = { [4] = 'a', [5] = 'b' };
static volatile int count;
static char storage[1024];
extern void invalid_length(void);
INLINE void verify(char *dst, size_t n) {
    size_t limit = __builtin_object_size(dst, 1);
    if (__builtin_constant_p(limit < n) && limit < n) invalid_length();
}
int main(void) {
    char *const end = &storage[sizeof(storage)];
    verify(storage, end - storage);
    char buf[4];
    char *p = buf;
    int n = 0;
    printf("%d %d %d %d %d\n", fits(buf, "abcd"), check(buf, "abc"),
           check(p, string), fits(buf, string + 1), fits(buf, sparse + 4));
    int known = __builtin_constant_p(count + ++n);
    size_t size = __builtin_object_size(p + ++count, 0);
    printf("%d %d %d %d\n", known, count, n, size == (size_t)-1);
}
