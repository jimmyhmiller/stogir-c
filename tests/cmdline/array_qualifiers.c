#define DISCARD(x) 1
#if __STDC_VERSION__ <= 201710L
/* The first closing parenthesis belongs to a character constant. */
_Static_assert(DISCARD(1'2) + DISCARD(3'4) == 1, "character token");
# ifdef __STRICT_ANSI__
static int typeof = 3;
# else
static typeof(3) size = 3;
# endif
#else
_Static_assert(DISCARD(1'2) + DISCARD(3'4) == 2 && 1'23 == 12'3, "number tokens");
static typeof(3) size = 3;
#endif

#define IS(e, t) _Generic((e), t: 1, default: 0)
static int inspect(int n, int a[const 3], int b[volatile 3], int c[restrict],
                   int d[_Atomic], int e[static const 2][2])
{
    _Static_assert(IS(&a, int *const *), "const pointer");
    _Static_assert(IS(&b, int *volatile *), "volatile pointer");
    _Static_assert(IS(&c, int *restrict *), "restrict pointer");
    _Static_assert(IS(&d, int *_Atomic *), "atomic pointer");
    _Static_assert(IS(&e, int (*const *)[2]), "const pointer to array");
    const int *x = a;
    volatile int *y = b;
    void *p = c;
    const int (*v)[n] = 0;
    const int (*k)[3] = 0;
    const int (*u)[] = 0;
    _Static_assert(IS(n ? x : y, const volatile int *), "combine");
    _Static_assert(IS(n ? y : x, const volatile int *), "reverse");
    _Static_assert(IS(n ? p : x, const void *), "void qualifier");
    _Static_assert(IS(n ? x : (void *)0, const int *), "null constant");
    _Static_assert(sizeof(*(n ? v : k)) == sizeof(int[3]), "constant bound");
    _Static_assert(sizeof(*(n ? k : v)) == sizeof(int[3]), "reverse bound");
    _Static_assert(IS(n ? u : k, const int (*)[3]), "incomplete array");
#if __STDC_VERSION__ > 201710L
    _Static_assert(IS(n ? k : p, const void *), "array qualification");
#else
    _Static_assert(IS(n ? k : p, void *), "element qualification");
#endif
    int zero[n] = {};
    return zero[n - 1] + b[0] + a[1] + e[1][1];
}

int main(void)
{
#if defined(__STRICT_ANSI__) && __STDC_VERSION__ <= 201710L
    int n = typeof;
#else
    int n = size;
#endif
    int x[3] = {1, 2, 3}, z[2][2] = {{4, 5}, {6, 7}};
    return inspect(n, x, x, x, x, z) != 10;
}
