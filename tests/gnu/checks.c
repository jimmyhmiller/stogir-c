// These declarations intentionally have no definitions. A successful
// link checks that the compiler proved the relevant facts at -O2.
extern void impossible(void);
extern const int *annotation;
static int calls;

// The address of an earlier inline temporary escapes to a call. A small
// record obtained later must still keep constant fields across calls.
struct record { unsigned id, limit; int index; };
static const struct record records[] = {{5, 10, 1}, {7, 11, 0}};
static inline __attribute__((always_inline)) struct record translate(unsigned n) { return records[n / 32]; }
static inline __attribute__((always_inline)) int *component(int *p, int n) {
    switch (n) {
    case 0: return p;
    case 1: return p + 1;
    case 2: return p + 2;
    case 3: return p + 3;
    default: impossible(); return 0;
    }
}
__attribute__((noinline)) int *select_entry(int *p, unsigned id, unsigned limit) {
    return id < limit ? p : 0;
}
static inline __attribute__((always_inline)) int *lookup_field(int *p, unsigned n) {
    const struct record r = translate(n);
    p = select_entry(p, r.id, r.limit);
    return component(p, r.index);
}
__attribute__((noinline)) void fill(unsigned *p) { *p = 2; }
static inline __attribute__((always_inline)) void temporary(void) { unsigned w[12]; fill(w); }
int sum_fields(int *p) {
    temporary();
    return *lookup_field(p, 3) + *lookup_field(p, 41);
}

static inline __attribute__((always_inline)) int predicate(int v, const int *unused) {
    return v > 1;
}
static const int *effect(void) {
    ++calls;
    return 0;
}
static __attribute__((noinline)) unsigned bound(unsigned count) {
    if (count > 12) impossible();
    return count + 1;
}
static unsigned relay(unsigned count) { return bound(count); }
static inline __attribute__((always_inline)) int require_bit(unsigned flags) {
    if (!(flags & 0x90)) impossible();
    return flags == 0x10;
}
static int choose(int drop) {
    unsigned long long flags = 0x90;
    if (drop) flags &= ~0x80ULL;
    return require_bit(flags);
}

struct item { int value; unsigned char size; };
static const struct item items[] = {{2, 3}, {8, 10}, {4, 6}};
static inline const struct item *lookup(unsigned i) {
    if (i < sizeof(items) / sizeof(*items)) return &items[i];
    return &items[0];
}

static inline void *tagged(unsigned long id) {
    ({ int invalid = (long)id < 0;
       if (invalid) ++calls;
       __builtin_expect(!!invalid, 0); });
    return (void *)((id << 1) | 1);
}

static int check(unsigned value) {
    int n = value / 8;
    if (n < 0) impossible();
    const struct item *p = lookup(1);
    if (p->size != 10) impossible();
    if ((unsigned long)tagged(0) != 1) impossible();
    return n;
}

// A label reached solely from inside a dead suffix cannot revive it.
// A goto from an earlier statement or a later sibling can enter it.
struct tag { unsigned long bits; };
static inline _Bool supported(struct tag t) { return 0; }
static int dead_loop(struct tag t) {
    if (!supported(t)) return 5;
    for (;;) {
        if (t.bits) goto out;
        impossible();
    out:
        break;
    }
    return 0;
}
static int taken(int x) {
    if (x) goto target;
    return 3;
target:
    return 4;
}
static int sibling(int x) {
    if (x) {
        return 1;
    back:
        return 2;
    } else goto back;
}

static const double fraction = 1.25;
int comparisons(int x, int y) {
    if ((int)fraction != 1) impossible();
    if (x == y && x != y) impossible();
    if (x > y && y > x) impossible();
    if (!(x <= y || x > y)) impossible();
    if ((0u << (x & 31)) || (-1 >> (y & 31)) != -1) impossible();
    // The second comparison uses unsigned ordering and can still succeed.
    return x < y && (unsigned)x > (unsigned)y;
}

#if __SIZEOF_POINTER__ == 8
// Taking the address for an inline update and cleanup does not expose
// this object. Its state shares an initializer store with four padding
// bytes. The loop guard rules out state zero, even across an inner loop.
struct cursor {
    unsigned state;
    unsigned long index;
    int *seen, *total;
};
static __attribute__((always_inline)) inline void finish_cursor(struct cursor *c)
{
    if (c->seen) ++*c->seen;
    if (c->total) *c->total += c->index;
}

static __attribute__((always_inline)) inline void advance_cursor(struct cursor *c, int *out)
{
    switch (c->state) {
    case 0: impossible(); return;
    case 1:
    case 2: c->state = 0; return;
    case 3: if (!c->index) { c->state = 0; return; } break;
    }
    c->total = out;
    ++c->index;
    c->state = 2;
}

static __attribute__((noinline)) int walk(unsigned long n, volatile unsigned *stop)
{
    int total = 0;
    for (struct cursor c __attribute__((cleanup(finish_cursor))) = { .state = 3, .index = n };
         c.state; advance_cursor(&c, &total)) {
        for (unsigned i = 0; i < *stop; ++i) ++total;
    }
    return total;
}
#endif

int main(void) {
    volatile int drop = 1;
    if (!predicate(2, annotation) || !predicate(3, effect()) || calls != 1) return 1;
    if (relay(1) != 2 || bound(12) != 13) return 2;
    if (!choose(drop) || choose(0)) return 3;
    if (dead_loop((struct tag){drop}) != 5) return 5;
    if (taken(drop) != 4 || taken(0) != 3) return 6;
    if (sibling(drop) != 1 || sibling(0) != 2) return 7;
    if (check(~0u) != 536870911 || calls != 1) return 4;
    int values[] = {4, 5};
    if (sum_fields(values) != 9) return 8;
    if (!comparisons(-1, 0) || comparisons(2, -1)) return 9;
#if __SIZEOF_POINTER__ == 8
    volatile unsigned stop = 2;
    if (walk(0, &stop) != 2 || walk(7, &stop) != 12) return 10;
#endif
    return 0;
}
