/* A label's address is the same each time it is taken in one function.
   In two copies of the function it may be, and need not be, the same. A
   static initializer retains the identities in the original function. */
static void *first, *second;

static inline void remember(void **slot, int on)
{
    if (on) {
    point:
        *slot = &&point;
    }
}

__attribute__((noinline)) static void left(int n) { remember(&first, n); }
__attribute__((noinline)) static void right(int n) { remember(&second, n); }

static inline int go(int which)
{
    void *dest = which ? &&yes : &&no;
    __asm__ volatile ("" : "+r"(dest));
    goto *dest;
yes:
    return 15;
no:
    return 24;
}

static inline int fixed(int which)
{
    static void *const table[] = { &&a, &&b };
    void *dest = table[which];
    __asm__ volatile ("" : "+r"(dest));
    goto *dest;
a:
    return 3;
b:
    return 7;
}

/* A label attribute must leave the following asm statement intact.
   Tied operands make the result observable without target instructions. */
static int attributed(int n)
{
    int v = -1, w = 0;
    goto set;
set: __attribute__((unused))
    __asm__ volatile ("" : "=r"(v) : "0"(n));
    [[]] __asm__ volatile ("" : "=r"(w) : "0"(v + 1));
    return w;
}

int main(void)
{
    left(1);
    right(1);
    if (!first || !second) return 1;
    void *was = first;
    left(1);
    if (first != was) return 2;
    if (go(1) != 15 || go(0) != 24) return 3;
    if (fixed(0) != 3 || fixed(1) != 7) return 4;
    if (attributed(17) != 18) return 5;
    return 0;
}
