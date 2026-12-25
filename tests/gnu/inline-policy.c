// Compile twice and link the two objects. The strong definition in the
// driver must replace the weak one even for calls from its own file.
#define STEP(x) (((x) * 37u) ^ 12345u)
#define FOUR(x) STEP(STEP(STEP(STEP(x))))
#define SIXTEEN(x) FOUR(FOUR(FOUR(FOUR(x))))
#define LONG(x) SIXTEEN(SIXTEEN(SIXTEEN(SIXTEEN(x))))

#ifdef DRIVER
unsigned optional(unsigned x) { return x + 7; }
long recurse(long x) { return 100 + x; }
long accumulate(long x) { return 100 + x; }
long original_recurse(long);
long original_accumulate(long);
unsigned run(unsigned);
unsigned force_call(unsigned);
unsigned once_call(unsigned);
unsigned middle_call(unsigned);
unsigned many_calls(unsigned);
unsigned lookup_calls(unsigned);
unsigned taken_call(unsigned);
unsigned shared_calls(unsigned);
unsigned nested_calls(unsigned);
unsigned repeated_calls(unsigned);
unsigned nested_once(unsigned);
unsigned alias_call(unsigned);
unsigned other_name(unsigned);
unsigned used_call(unsigned);
unsigned result_bits(void);
unsigned config_call(unsigned *);
const char section_start[] = "data";
extern unsigned (*saved)(unsigned);

int main(void) {
    unsigned x = 123;
    if (run(x) != x + 7 + STEP(x) + 13) return 1;
    if (force_call(x) != LONG(x)) return 2;
    unsigned first = LONG(x);
    if (once_call(x) != LONG(first)) return 3;
    if (middle_call(x) != SIXTEEN(FOUR(FOUR(x)))) return 14;
    if (taken_call(x) != saved(x)) return 4;
    if (shared_calls(x) != LONG(first)) return 5;
    if (alias_call(x) != other_name(x) || other_name(x) != first) return 6;
    if (used_call(x) != first) return 7;
    if (result_bits() != 96) return 8;
    unsigned count = 0;
    if (config_call(&count) != 23 || count != 1) return 9;
    if (original_recurse(3) != 102 || original_accumulate(3) != 104) return 10;
    if (nested_calls(x) != LONG(first) || nested_once(x) != first) return 12;
    unsigned repeated = x;
    for (int i = 0; i < 12; ++i) repeated = SIXTEEN(repeated);
    if (repeated_calls(x) != repeated) return 13;
    for (unsigned i = 0; i < 64; i++) {
        unsigned v = i;
        for (int j = 0; j < 5; ++j)
            v = FOUR(v) ^ ((v & 3) == 0 ? 17u : (v & 3) == 1 ? 19u : 23u);
        if (lookup_calls(i) != v) return 11;
    }
    unsigned y = x;
    for (int i = 0; i < 6; ++i) y = LONG(y);
    return many_calls(x) != y;
}
#else
static unsigned pinned(unsigned) __attribute__((__noinline__));
static unsigned pinned(unsigned x) { return STEP(x); }
static __attribute__((noinline)) unsigned fixed(void) { return 13; }
// Larger than its call, and called from this one place.
static unsigned middle(unsigned x) { return SIXTEEN(FOUR(FOUR(x))); }
unsigned middle_call(unsigned x) { return middle(x); }
__attribute__((weak, always_inline)) unsigned optional(unsigned x) { return x; }
unsigned run(unsigned x) { return optional(x) + pinned(x) + fixed(); }

// Enter the weak body through a second name. Its call still names
// the strong definition, even when the call looks like recursion.
__attribute__((weak)) long recurse(long x) {
    if (!x) return 1;
    return recurse(x - 1);
}
__attribute__((weak)) long accumulate(long x) {
    if (!x) return 1;
    return accumulate(x - 1) + 2;
}
long original_recurse(long) __attribute__((alias("recurse")));
long original_accumulate(long) __attribute__((alias("accumulate")));

// The attribute by itself applies even without the inline keyword.
__attribute__((always_inline)) unsigned required(unsigned x) { return LONG(x); }
unsigned force_call(unsigned x) { return required(x); }

// A small decision tree can be profitable even with many callers.
static unsigned lookup(unsigned x) {
    unsigned tag = x & 3;
    if (tag == 0) return FOUR(x) ^ 17u;
    if (tag == 1) return FOUR(x) ^ 19u;
    return FOUR(x) ^ 23u;
}
unsigned lookup_calls(unsigned x) {
    return lookup(lookup(lookup(lookup(lookup(x)))));
}

// More than 90 statements, but no other use needs the original body.
#define FOUR_STEPS x = STEP(x); x = STEP(x); x = STEP(x); x = STEP(x);
#define SIXTEEN_STEPS FOUR_STEPS FOUR_STEPS FOUR_STEPS FOUR_STEPS
#define MANY_STEPS SIXTEEN_STEPS SIXTEEN_STEPS SIXTEEN_STEPS SIXTEEN_STEPS
static unsigned once(unsigned x) { MANY_STEPS MANY_STEPS return x; }
static unsigned forward(unsigned x) { return once(x); }
unsigned once_call(unsigned x) { return forward(x); }

// Linux can disable a feature with a constant early return and omit the
// corresponding linker symbols. Even under -fno-inline-functions-called-once,
// the reachable stub fits the ordinary budget. Keep argument side effects.
extern const char section_start[];
static unsigned configured(const char *start, unsigned x) {
    unsigned enabled = x;
    if (!0) return 23;
    MANY_STEPS MANY_STEPS
    return x + start[0] + enabled;
}
unsigned config_call(unsigned *counter) {
    return configured(section_start, ++*counter);
}

// Inlining must preserve constants computed through private pointers.
static inline void set_bit(unsigned *bits, unsigned bit) {
    *bits |= 1u << bit;
}
static unsigned local_bits(void) {
    unsigned bits = 0;
    set_bit(&bits, 5);
    set_bit(&bits, 6);
#if defined(__OPTIMIZE__) && !defined(TEST_OUT_OF_LINE)
    // Constant propagation through the writes needs set_bit in this body.
    if (!__builtin_constant_p(bits)) return 0;
#endif
    return bits;
}
unsigned result_bits(void) { return local_bits(); }

// One statement can still represent substantial work.
static unsigned many(unsigned x) { return LONG(x); }
unsigned many_calls(unsigned x) { return many(many(many(many(many(many(x)))))); }
static unsigned taken(unsigned x) { return LONG(x); }
unsigned (*saved)(unsigned) = taken;
unsigned taken_call(unsigned x) { return taken(x); }

// A body referenced only once in C can still get duplicated.
static unsigned shared(unsigned x) { return LONG(x); }
static unsigned wrapper(unsigned x) { return shared(x); }
unsigned shared_calls(unsigned x) { return wrapper(wrapper(x)); }

// A small wrapper can hide a large mandatory expansion. Retain the
// two reusable wrappers, while keeping the forced calls inlined.
#define FORCE static inline __attribute__((always_inline))
FORCE unsigned nested(unsigned x) { return required(x); }
static unsigned big_wrapper(unsigned x) { return nested(x); }
unsigned nested_calls(unsigned x) { return big_wrapper(big_wrapper(x)); }
static unsigned one_wrapper(unsigned x) { return nested(x); }
unsigned nested_once(unsigned x) { return one_wrapper(x); }

// Even small mandatory callees add up through multiple layers.
FORCE unsigned medium(unsigned x) { return SIXTEEN(x); }
FORCE unsigned pair(unsigned x) { return medium(medium(x)); }
static unsigned repeated(unsigned x) { return pair(pair(pair(x))); }
unsigned repeated_calls(unsigned x) { return repeated(repeated(x)); }

static unsigned aliasee(unsigned x) { return LONG(x); }
unsigned other_name(unsigned) __attribute__((alias("aliasee")));
unsigned alias_call(unsigned x) { return aliasee(x); }
static __attribute__((used)) unsigned retained(unsigned x) { return LONG(x); }
unsigned used_call(unsigned x) { return retained(x); }
#endif
