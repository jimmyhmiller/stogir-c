#include <stdio.h>

/* Inline definitions of library functions that call the functions they are of.
   Those calls are of the library's, not of the inline definition again, however
   much they look like a function that goes round to itself. */
extern __inline__ __attribute__((__gnu_inline__))
long labs(long a) { return a > 5 ? __builtin_labs(a) : a + 1000; }

extern __inline__ __attribute__((__gnu_inline__))
char *strpbrk(const char *a, const char *b)
{
    if (!*b) return 0;
    return __builtin_strpbrk(a, b);
}

extern __inline__ __attribute__((__gnu_inline__))
int strcmp(const char *a, const char *b)
{
    if (a == b) return 0;
    return __builtin_strcmp(a, b);
}

/* And one that does go round to itself. */
static long sum(long n, long so_far) { return n == 0 ? so_far : sum(n - 1, so_far + n); }

int main(int argc, char **argv)
{
    const char *volatile text = "hello world", *volatile other = "wr";
    volatile long far = 70, near = -3;
    long a = labs(far), b = labs(near);
    const char *at = strpbrk(text, other), *none = strpbrk(text, other + 2);
    printf("%ld %s %d %d %d\n", a, at, none == 0, strcmp(text, text), strcmp(text, other) < 0);
    printf("%ld %ld\n", b == 997 || b == 3 ? 1L : 0L, sum(argc * 1000L, 0));
    return 0;
}
