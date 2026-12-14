/* These checks disappear only when the constant from the caller is known.
   Keep enough of them to exceed the normal budget if counted as calls. */
extern void bad_width(void) __attribute__((__error__("invalid " "width")));
#define CHECK(n) do { if ((n) > 16) bad_width(); } while (0)
#define FOUR(n) CHECK(n); CHECK(n); CHECK(n); CHECK(n)

static inline void check_width(unsigned n) {
    FOUR(n);
    FOUR(n);
}

static inline unsigned field(unsigned v, unsigned n) {
    check_width(n);
    return v & ((1u << n) - 1);
}

static inline unsigned low_byte(unsigned v) {
    return field(v, 8);
}

static inline unsigned pair(unsigned v) {
    return low_byte(v) + low_byte(v >> 8);
}

unsigned sum(unsigned v) {
    return pair(v) + pair(v >> 16);
}

#ifdef INVALID
unsigned rejected(unsigned v) { return field(v, 17); }
#else
/* Taking the address is distinct from a call. The only call below is
   unreachable. Its diagnostic must disappear with the dead branch. */
extern void bad_width(void);
void (*address)(void) = bad_width;
static void unused(void) { bad_width(); }
void valid(void) { if (0) bad_width(); }
#endif
