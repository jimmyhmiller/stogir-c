/* KVM checks a fixed-size table index inside an always_inline function. */
extern void invalid_index(void)
    __attribute__((error("invalid fixed counter index")));
extern unsigned lookup(unsigned index);

static inline __attribute__((always_inline)) unsigned get(unsigned index)
{
#if defined(PARAMETER)
    index += 3;
#elif defined(ADDRESS)
    extern void update_index(unsigned *);
    update_index(&index);
#endif
    if (index >= 3) invalid_index();
    return lookup(index);
}

unsigned counts(void)
{
    int i;
    unsigned sum = 0;
    for (i = 0; i < 3; ++i) {
        sum += get(i);
    }
    return sum;
}

#if defined(OUTSIDE)
unsigned after(void)
{
    int i;
    for (i = 0; i < 3; i++) lookup(i);
    return get(i);
}
#elif defined(TOO_MANY)
unsigned longer(void)
{
    unsigned sum = 0;
    for (int i = 0; i < 4; ++i) sum += get(i);
    return sum;
}
#elif defined(NEGATIVE)
unsigned negative(void)
{
    unsigned sum = 0;
    for (int i = -1; i < 3; ++i) sum += get(i);
    return sum;
}
#elif defined(WRITE)
unsigned change(int n)
{
    unsigned sum = 0;
    for (int i = 0; i < 3; ++i) {
        if (n) i = 4;
        sum += get(i);
    }
    return sum;
}
#elif defined(ALIAS)
extern void adjust(int *p);
unsigned alias(void)
{
    unsigned sum = 0;
    for (int i = 0; i < 3; ++i) {
        adjust(&i);
        sum += get(i);
    }
    return sum;
}
#elif defined(JUMP)
unsigned enter(int n)
{
    int i = n;
    unsigned sum = 0;
    if (n == 6) goto inside;
    for (i = 0; i < 3; ++i) {
    inside:
        sum += get(i);
    }
    return sum;
}
#elif defined(CAST)
unsigned byte_index(void)
{
    unsigned sum = 0;
    for (int i = 0; i < 130; ++i)
        sum += get((signed char)i);
    return sum;
}
#endif
