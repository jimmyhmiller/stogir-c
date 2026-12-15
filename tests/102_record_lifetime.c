extern int printf(const char *, ...);

struct state {
    unsigned next;
    unsigned seed;
    unsigned *items;
    unsigned scratch[8];
};

#define KEEP static __attribute__((noinline))
#define LOCAL static __attribute__((always_inline)) inline

static unsigned *published;
KEEP void save(unsigned *p)
{
    published = p;
}

KEEP unsigned *choose(unsigned *p, unsigned *q, int flag)
{
    return flag ? p : q;
}

KEEP unsigned consume(struct state *s)
{
    return (s->next + 3u) * (s->seed + 11u) + s->scratch[s->next & 7];
}

/* A late escape, followed by another invocation in the same stack
   space, must not affect any of the earlier direct accesses. */
LOCAL unsigned collect(unsigned *items, unsigned n, unsigned seed)
{
    struct state s = {0, seed, items, {0}};
    for (unsigned i = 0; i < n; ++i) {
        s.items[s.next] = s.seed + i * 13u;
        ++s.next;
    }
    return consume(&s);
}

/* Every arm publishing an address invalidates the assumption that a
   store through an unrelated pointer cannot change this instance. */
LOCAL unsigned exposed(unsigned *out, unsigned n, unsigned seed)
{
    struct state s = {0, seed, out, {0}};
    if (seed & 1) save(&s.next);
    else save(out);
    for (unsigned i = 0; i < n; ++i) {
        *published = seed ^ i;
        ++s.next;
    }
    unsigned *alias = choose(out, &s.seed, seed & 2);
    for (unsigned i = 0; i < n; ++i) {
        *alias = i * 7 + s.next;
        s.seed += i;
    }
    save(out);
    return consume(&s);
}

/* Publication on a later trip must reach earlier blocks through the
   back edge. The indexed store may also write the exact field read. */
LOCAL unsigned repeated(unsigned *items, unsigned n)
{
    struct state s = {0, n, items, {0}};
    unsigned *p = items;
    for (unsigned i = 0; i < n; ++i) {
        *p = i * 3;
        s.next += i;
        p = i & 1 ? &s.next : items;
        s.scratch[i & 7] = s.next;
        s.scratch[0] += 2;
    }
    return consume(&s);
}

int main(void)
{
    unsigned items[64] = {0}, sum = 0;
    for (unsigned i = 0; i < 256; ++i) {
        unsigned n = i & 63;
        sum = sum * 33 + collect(items, n, i);
        sum = sum * 33 + exposed(items, n, i);
        sum = sum * 33 + repeated(items, n);
        sum += items[n >> 1];
    }
    printf("%u\n", sum);
}
