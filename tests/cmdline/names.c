/* Words that later dialects, or GNU C, took for keywords are names before. */
#if NAMES >= 1
typedef struct set { int restrict; } *pset;
static int total(a, restrict)
pset a;
int restrict;
{
    register int i, sum = 0;
    for (i = 0; i < restrict; i++) sum += a->restrict;
    if (sum < 0) goto restrict;
    return sum;
restrict:
    return -1;
}
#else
static int total(int *restrict a, int count) { return *a * count; }
#endif

#if NAMES >= 2
static int asm(int inline) { return inline + 1; }
enum { typeof = 4 };
#else
static __inline int plus(int x) { return x + 1; }
enum { four = 4 };
#if !defined __STRICT_ANSI__
extern int also(int) asm("elsewhere");
typeof(four) other;
#endif
extern int renamed(int) __asm__("elsewhere");
#endif

int main(void)
{
#if NAMES >= 1
    struct set s = { 7 };
#else
    int s = 7;
#endif
    int *__restrict p = 0;
    __asm__ volatile("");
#if NAMES >= 2
    return total(&s, 3) != 21 || asm(typeof) != 5 || p;
#else
    return total(&s, 3) != 21 || plus(four) != 5 || p;
#endif
}
