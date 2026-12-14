/* A disabled feature clears an incoming mode. Its dependent flag is
   passed to an out-of-line helper, as in x86 signal frame restoration. */
extern int enabled(void);
extern void unavailable(void);

static __attribute__((noinline)) int restore(_Bool legacy, int n)
{
    if (__builtin_expect(!!(!legacy), 1))
        return n + 1;
    unavailable();
    return n;
}

int restore_frame(int mode, int n)
{
    _Bool legacy = 0;
    mode &= (0 || 0);
    if (mode && enabled())
        legacy = 1;
    return restore(legacy, n);
}

/* A zero on the wrong side of && cannot suppress a call. Neither can a
   zero on the left of ||, a live mask, a write, or a jump into the arm. */
#define CHECK(name) \
    extern void name##_used(void); \
    static __attribute__((noinline)) void name(_Bool flag) \
    { if (flag) name##_used(); }
CHECK(either)
CHECK(right)
CHECK(masked)
CHECK(mutated)
CHECK(jumped)
CHECK(toggled)

int test_modes(int mode, int incoming)
{
    _Bool a = 0, b = 0, c = 0, d = 0, e = 0, f = 0;
    mode &= 0;
    if (mode || enabled()) a = 1;
    mode &= 0;
    if ((mode = enabled()) && mode) b = 1;
    mode = incoming;
    mode &= 1;
    if (mode && enabled()) c = 1;
    mode &= 0;
    mode += incoming;
    if (mode && enabled()) d = 1;
    if (incoming) goto enter;
    mode &= 0;
    if (mode && enabled()) {
    enter:
        e = 1;
    }
    mode = incoming;
    mode ^= 0;
    if (mode && enabled()) f = 1;
    either(a);
    right(b);
    masked(c);
    mutated(d);
    jumped(e);
    toggled(f);
    return mode;
}

CHECK(vol)
CHECK(atomic)
void observable(volatile int v, _Atomic int a)
{
    _Bool s = 0, t = 0;
    v &= 0;
    if (v && enabled()) s = 1;
    a &= 0;
    if (a && enabled()) t = 1;
    vol(s);
    atomic(t);
}
