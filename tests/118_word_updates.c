// A store can change signedness without changing any of the bits.
// Immediate updates must also respect source width, address and uses.
extern int printf(const char *, ...);
#define KEEP static __attribute__((noinline))

struct counters {
    unsigned long wide;
    int count;
    unsigned tag;
    unsigned short small;
};

KEEP void inc(int *p) { ++*p; }
KEEP void dec(int *p) { --*p; }
KEEP void adjust(struct counters *p)
{
    p->count -= 129;
    p->tag += 0x80000000u;
    p->wide += 0xffffffffUL;
    p->small -= 3;
}
KEEP void wrap(unsigned *p) { --*p; }
KEEP unsigned live(unsigned *p) { return ++*p; }
KEEP void other(unsigned *p, unsigned *q) { *q = *p - 1; }
KEEP void clobber(unsigned *p, unsigned *q)
{
    unsigned old = *p;
    *q = 17;
    *p = old + 3;
}
KEEP unsigned visible(volatile unsigned *p)
{
    *p += 7;
    return *p;
}

int main(void)
{
    unsigned long h = 1;
    for (int i = -127; i < 128; ++i) {
        struct counters c = { (unsigned long)i, 5 * i, (unsigned)i, (unsigned short)i };
        unsigned b = 31;
        inc(&c.count);
        h = h * 31 + c.count;
        dec(&c.count);
        wrap(&c.tag);
        h = h * 31 + c.tag;
        adjust(&c);
        h = h * 31 + c.wide + c.count + c.tag + c.small;
        h = h * 31 + live(&c.tag);
        other(&c.tag, (i & 1) ? &b : &c.tag);
        clobber(&c.tag, (i & 2) ? &b : &c.tag);
        h = h * 31 + visible(&c.tag) + b;
    }
    printf("%lu\n", h);
}
