/* Model compile-time checks in min/max and register-access helpers.
   None of the references to invalid() should survive optimization. */
extern void invalid(void);
#define REQUIRE(e) do { if (!(e)) invalid(); } while (0)
#define POSITIVE(x) REQUIRE(__builtin_constant_p((long long)(x) >= 0) && (long long)(x) >= 0)

struct leaf { unsigned a, b; int reg; };
static const struct leaf entries[] = {{1, 2, 2}, {4, 5, 3}};
static inline __attribute__((always_inline)) struct leaf lookup(int index)
{
    return entries[index];
}

int register_index(void)
{
    struct leaf entry = lookup(1);
    switch (entry.reg) {
    case 0: case 1: case 2: case 3: return entry.reg;
    default: invalid(); return -1;
    }
}

int from_register(unsigned code)
{
    switch (code) {
    case 128: case 256: return 1;
    case 768: REQUIRE((int)code == 768); return 2;
    default: return 0;
    }
}

int clamp(unsigned a, unsigned b, int small, unsigned short q)
{
    int n = (int)q + 1;
    POSITIVE(n);
    unsigned m = a < 256u ? a : 256u;
    int x = small ? 1 : (int)(b < m ? b : m);
    POSITIVE(x);
    return x + n;
}

int chunks(int bytes)
{
    int count = 0;
    while (bytes > 0) {
        POSITIVE(bytes);
        bytes -= bytes < 256 ? bytes : 256;
        ++count;
    }
    return count;
}

unsigned tier(void)
{
    int t;
    for (t = 1; t < 4u; t++) {
        POSITIVE(t);
        __asm__ volatile("" : : "r"(t));
    }
    return t;
}

// Recover a bound through several direct internal calls. An escaping
// function pointer, a mutated parameter or an unchecked conversion must
// invalidate that proof.
static __attribute__((noinline)) unsigned count_words(unsigned n)
{
    REQUIRE(n <= 4);
    return 2 * n;
}
static __attribute__((noinline)) unsigned forward_count(unsigned n)
{
    return count_words(n + 1);
}
unsigned measure(int large)
{
    return large ? forward_count(3) : forward_count(0);
}

/* When huge pages are disabled, both the initial order and every
   fallback order are zero. The unavailable helper must disappear even
   if the allocator and its caller remain separate functions. */
static int first_order(unsigned mask) { return 0; }
static int next_order(unsigned *mask, int previous) { return 0; }
static __attribute__((noinline)) int allocate(unsigned order, int pages)
{
    if (order) invalid();
    return pages;
}
int allocate_pages(unsigned mask, int pages)
{
    int order = first_order(mask);
    do {
        pages = allocate(order, pages);
        if (!order) break;
        order = next_order(&mask, order);
    } while (mask);
    return pages;
}

static __attribute__((noinline)) int fault(_Bool huge, int page)
{
    if (huge) invalid();
    return page;
}
int small_page(int page) { return fault(0, page); }

extern void alternative(void), after_store(void), escaped(void), modify(unsigned *);
static __attribute__((noinline)) void two_callers(unsigned flag)
{
    if (flag) alternative();
}
static __attribute__((noinline)) void by_address(unsigned flag)
{
    modify(&flag);
    if (flag) after_store();
}
static __attribute__((noinline)) void by_pointer(unsigned flag)
{
    if (flag) escaped();
}
void (*call_flag)(unsigned) = by_pointer;
void exercise_flags(int n)
{
    two_callers(0);
    if (n) two_callers(1);
    by_address(0);
    by_pointer(0);
}

extern void via_pointer(void), changed(void), truncated(void);
static __attribute__((noinline)) unsigned indirect(unsigned n)
{
    if (n > 4) via_pointer();
    return n;
}
unsigned (*exported_count)(unsigned) = indirect;
unsigned small_count(void) { return indirect(2); }

extern unsigned unknown_value(void);
static __attribute__((noinline)) unsigned reassigned(unsigned n)
{
    n += unknown_value();
    if (n > 4) changed();
    return n;
}
unsigned change_count(void) { return reassigned(1); }

struct request { unsigned long long length, offset; };
unsigned checked_range(struct request r)
{
    unsigned long long pos, length;
    if (r.offset >= 0x7fffffffffffffffULL) return 0;
    length = r.length;
    pos = r.offset;
    POSITIVE(0x7fffffffffffffffLL - pos);
    return length;
}
unsigned unchecked_range(struct request r)
{
    unsigned long long pos;
    if ((unsigned)r.offset > 4) return 0;
    pos = r.offset;
    if (pos > 4) truncated();
    return pos;
}

/* A folded query and the same comparison evaluated normally must
   agree when one operand is a local initialized to the type maximum. */
#define CLAMP(type, x, max) do { \
    type low = (x) + 1, high = (max); \
    if (__builtin_constant_p(low > high) && low > high) invalid(); \
} while (0)

void clamp_bounds(unsigned char *table, unsigned word)
{
    CLAMP(unsigned char, table[1], 255);
    CLAMP(unsigned, word, ~0u);
    if (__builtin_constant_p(word++ > 3u)) invalid();
}

/* After widening the unsigned word, only a zero input can make its
   predecessor reach the maximum. The second guard still allows it. */
extern void zero_input(void);
void positive_predecessor(int value)
{
    if (value <= 0) return;
    unsigned long long prev = (unsigned)(value - 1);
    if (prev >= 0xffffffffULL) invalid();
}

void nonnegative_predecessor(int value)
{
    if (value < 0) return;
    unsigned long long prev = (unsigned)(value - 1);
    if (prev >= 0xffffffffULL) zero_input();
}
