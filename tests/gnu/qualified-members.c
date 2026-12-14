struct state {
    unsigned word;
    struct { unsigned x; } item;
    unsigned bytes[2][4];
    unsigned bits:5;
    unsigned *ptr;
};

volatile struct state g;
extern const struct state *h;
extern struct outer {
    volatile struct { unsigned member; };
} outer;

#define SAME(x, type) __builtin_types_compatible_p(__typeof__(x), type)
_Static_assert(SAME(&h->word, const unsigned *), "const through arrow");
_Static_assert(SAME(&g.word, volatile unsigned *), "volatile member");
_Static_assert(!SAME(&g.item.x, unsigned *), "nested member");
_Static_assert(SAME(&g.bytes[1][2], volatile unsigned *), "nested array");
_Static_assert(SAME(&g.ptr, unsigned *volatile *), "qualify the pointer");
_Static_assert(SAME(&*g.ptr, unsigned *), "ordinary pointee");

// All six reads are observable even when the result is discarded.
void observe(void) {
    (void)g.word;
    (void)g.item.x;
    (void)g.bytes[1][2];
    (void)g.bits;
    (void)g.ptr;
    (void)outer.member;
    g.word = 1;
    g.word = 2;
}

unsigned wait_ready(volatile struct state *p) {
    while (!p->word) {}
    return p->item.x;
}
