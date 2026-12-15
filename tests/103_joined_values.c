extern int printf(const char *, ...);

#define KEEP static __attribute__((noinline))
#define INLINE static __attribute__((always_inline)) inline

struct pair { int *key, *value; };

INLINE struct pair lookup(int *keys, int *values, int n, int which)
{
    for (int i = 0; i < n; ++i)
        if (keys[i] == which)
            return (struct pair){keys + i, values + i};
    return (struct pair){0, 0};
}

/* On the failure edge, neither pointer may be dereferenced. On
   success both belong to the same iteration. */
KEEP int fetch(int *keys, int *values, int n, int which)
{
    struct pair p = lookup(keys, values, n, which);
    if (!p.key) return -1;
    return *p.key + *p.value;
}

KEEP int mixed(int flag, int *p, int *q, int key)
{
    int *x, *y;
    if (flag) { x = p; y = q; }
    else { x = 0; y = &key; }
    if (x) return *x ^ *y;
    return 37 + *y;
}

/* A second phi distinguishes both incoming edges after the join,
   including the edge where the test's outcome is already known. */
KEEP int again(int flag, int x, int y)
{
    int n = flag ? x : -1;
    int k = flag ? y : x;
    int value = n == -1 ? k - 17 : k + n;
    return k == 3 ? value + 5 : value;
}

int main(void)
{
    int k[] = {1, 4, 3, 8, 3};
    int v[] = {2, 5, 12, 19, 20};
    unsigned sum = 0;
    for (int i = -7; i < 16; ++i) {
        for (int j = 0; j <= 5; ++j) {
            sum = 31 * sum + fetch(k, v, j, i);
            sum = 31 * sum + mixed(i & 1, j ? k : 0, v, i);
            sum = 31 * sum + again(j & 1, i, j);
        }
    }
    printf("%u\n", sum);
}
