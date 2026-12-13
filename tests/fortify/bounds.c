// Inspect which diagnostics survive after inlining. There is no link step.
#define INLINE static inline __attribute__((always_inline))

extern void too_many(void);
extern void too_long(void);
extern void should_fit(void);
extern void never_constant(void);
static const char known[] = "hello";
static char buffer[4];

INLINE unsigned length(const char *p) {
    unsigned capacity = __builtin_object_size(p, 1);
    if (capacity == (unsigned)-1)
        return __builtin_strlen(p);
    return __builtin_strlen(p);
}
INLINE unsigned count(const char *p) {
    unsigned n;
    n = length(p) + 1;
    return n;
}
INLINE void check(char *dst, const char *src, unsigned size) {
    const unsigned limit = __builtin_object_size(dst, 1);
    unsigned n;
    n = count(src);
    if (__builtin_constant_p(limit < size) && limit < size) too_many();
    if (__builtin_constant_p(limit < n) && limit < n) too_long();
    if (__builtin_constant_p(limit >= size) && limit >= size) should_fit();
}
void test(unsigned unknown) {
    check(buffer, known, 9);
    if (__builtin_constant_p(unknown)) never_constant();
}

// A query inside an inlined helper can see a shift count outside the
// promoted width. Hardware masking must not turn it into a field value.
INLINE void field(unsigned bits) {
    if (__builtin_constant_p((1ULL << (bits - 13)) - 1) &&
        (1ULL << (bits - 13)) - 1 > 0xffff)
        never_constant();
}

int select_operator(int a, int b) {
    field(12);
    if (!__builtin_strcmp("<=", "<")) return a < b;
    if (!__builtin_strcmp("<=", "<=")) return a <= b;
    never_constant();
    return -1;
}
