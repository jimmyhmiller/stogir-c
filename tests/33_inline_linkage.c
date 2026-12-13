#include <stddef.h>
#include <stdio.h>

/* An explicit builtin in an extern inline wrapper calls the underlying
   function. Its address names the external definition as well. */
extern __inline__ __attribute__((__gnu_inline__, __always_inline__))
int memcmp(const void *a, const void *b, size_t n)
{
    return __builtin_memcmp(a, b, n);
}

static int (*volatile compare)(const void *, const void *, size_t) = memcmp;

inline int later(int value) { return value + 17; }
extern int later(int);

int main(int argc, char **argv)
{
    unsigned char a[8] = {1, 3, 5, 7}, b[8] = {1, 3, 8, 7};
    size_t n = (argc & 1) + 3;
    printf("%d %d %d\n", memcmp(a, b, n) < 0, compare(b, a, n) > 0, later(19));
    return 0;
}
