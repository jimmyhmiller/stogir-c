// Freestanding i386 cross-link test, also used to check real-mode syntax.
typedef unsigned long long u64;
typedef __builtin_va_list va_list;
struct result { unsigned x, y, z; };
struct args { unsigned first, second; };

_Static_assert(sizeof(void *) == 4 && sizeof(long) == 4, "ILP32");
_Static_assert(sizeof(long long) == 8 && _Alignof(long long) == 4, "i386 long long");

struct abi_align { char byte; u64 value; };
struct __attribute__((packed)) abi_packed { char byte; double value; };
_Static_assert(__alignof__(u64) == 8 && __alignof__(double[2]) == 8, "GNU preferred alignment");
_Static_assert(__alignof__(((struct abi_align *)0)->value) == 4, "ABI field alignment");
_Static_assert(__alignof__(((struct abi_packed *)0)->value) == 1, "packed field alignment");
_Static_assert(__alignof__(__typeof__(((struct abi_align *)0)->value)) == 8, "type vs member");

_Static_assert(__builtin_clzll(1) == 63, "64-bit count leading zeros");
_Static_assert(__builtin_popcountll(0x100000008ULL) == 2, "64-bit population count");
_Static_assert(__builtin_ctzll(1ULL << 49) == 49, "64-bit count trailing zeros");
_Static_assert(__builtin_ffsll(1ULL << 63) == 64, "64-bit find first set");
_Static_assert(sizeof(__builtin_bswap64(0)) == 8, "64-bit byte swap");

typedef union { const unsigned *words; const int *signed_words; } __attribute__((transparent_union)) words_t;
unsigned first_word(unsigned, words_t, unsigned);
int sum(int, ...);
double mixed(float, unsigned, double, unsigned, int, int);
float fraction(double, int);
u64 roundtrip(u64);
int cmp(double, double);
_Static_assert(sizeof(long double) == 12 && _Alignof(long double) == 4, "i386 x87");
long double extended(int, long double, int, long double);
long double extended_args(int, ...);
u64 x87_roundtrip(u64);
typedef float _Complex cf;
typedef double _Complex cd;
typedef long double _Complex cl;
cf twist_f(int, cf, int);
cd twist_d(cd, int);
cl twist_l(int, cl);
u64 transform(unsigned, u64, unsigned, unsigned);
struct result make(unsigned, unsigned, unsigned);
unsigned take(struct args, unsigned);
int __attribute__((regparm(0))) cdecl_test(int, int);
int __attribute__((regparm(3))) fast_test(int, int, int, int);
unsigned use_ptr(unsigned (*fn)(unsigned), unsigned);

#ifdef PROVIDER
int override(void) { return 73; }
cf twist_f(int i, cf x, int j)
{
    return ~x + (i - j);
}
cd twist_d(cd x, int i)
{
    return -x + i;
}
cl twist_l(int i, cl x)
{
    return x - i;
}
long double extended(int n, long double x, int m, long double y)
{
    long double z = x - y;
    return -(z * m) / n + 0x1p-63L;
}
long double extended_args(int n, ...)
{
    va_list ap;
    __builtin_va_start(ap, n);
    long double r = __builtin_va_arg(ap, long double);
    while (--n) r += __builtin_va_arg(ap, long double);
    __builtin_va_end(ap);
    return r;
}
u64 x87_roundtrip(u64 x)
{
    volatile long double y = x;
    return (u64)y;
}
unsigned first_word(unsigned a, words_t p, unsigned b)
{
    return a + *p.words * b;
}
double mixed(float x, unsigned a, double y, unsigned b, int c, int d)
{
    return (x + a) * (y - b) + (double)c / d;
}
float fraction(double a, int b)
{
    float r = (float)(a / b);
    return -r;
}
u64 roundtrip(u64 a)
{
    volatile double y = (double)a;
    return (u64)y;
}
int cmp(double x, double y)
{
    return (x == y) + 2*(x != y) + 4*(x < y) + 8*(x <= y) +
           16*(x > y) + 32*(x >= y) + 64*!!x + 128*(_Bool)y;
}
int sum(int count, ...)
{
    va_list xs;
    __builtin_va_start(xs, count);
    int result = 0;
    for (int i = 0; i < count; i++) result += __builtin_va_arg(xs, int);
    __builtin_va_end(xs);
    return result;
}

u64 transform(unsigned x, u64 y, unsigned r, unsigned z)
{
    return (x * y + ((y << r) ^ (y >> (64-r)))) - z;
}

struct result make(unsigned x, unsigned y, unsigned z)
{
    return (struct result){x + 1, y + 2, z + 3};
}

unsigned take(struct args a, unsigned c) { return a.first * 3 + a.second * 5 + c; }

int __attribute__((regparm(0))) cdecl_test(int a, int b) { return a + 2 * b; }
int __attribute__((regparm(3))) fast_test(int a, int b, int c, int d)
{
    return a + (b << 4) + (c << 8) + (d << 12);
}

unsigned use_ptr(unsigned (*fn)(unsigned), unsigned x) { return fn(x) + 9; }
#else
__attribute__((weak)) int override(void) { return 1; }
__asm__(".text\n.globl _start\n_start:\ncall check\nmov %eax,%ebx\nmov $1,%eax\nint $0x80\nud2");

static unsigned rotate(unsigned x) {
    __asm__("roll $7,%0" : "+r"(x));
    return x;
}

static __attribute__((always_inline)) inline unsigned add_const(unsigned x, unsigned delta) {
    __asm__("addl %1,%0" : "+r"(x) : "i"(delta));
    return x;
}

static int clean_count;
static void accumulate(int *x) { clean_count += *x; }
static int scoped(int v) {
    int a __attribute__((cleanup(accumulate))) = 8;
    for (int i = 0; i < 5; i++) {
        int b __attribute__((cleanup(accumulate))) = 1 << i;
        if (i < 2) continue;
        if (v) return i;
        break;
    }
    return 0;
}

static int large_range(u64 n) {
    switch (n) {
    case 0xfffffff0ULL ... 0x200000033ULL: return 42;
    default: return 0;
    }
}

static unsigned dynamic(unsigned n) {
    volatile unsigned *p = __builtin_alloca(sizeof(*p) * n);
    p[0] = 71;
    p[n-1] = 82;
    return p[0] + p[n-1];
}

extern int disabled_feature(void);
extern int absent_table[];

/* A change of signedness can split a range at zero. The first condition
   covers every input. Keep both endpoints of the second range live. */
static __attribute__((noinline)) int ranges(int n)
{
    if (!(n <= 0 || (unsigned long)(unsigned)(n - 1) < ~0U))
        return disabled_feature();
    if (n >= -1 && (unsigned)n - 2U >= ~2U) return 1;
    return 0;
}

static __attribute__((noinline)) int compare_sign(double n, int override_sign)
{
    double magnitude = __builtin_fabs(n);
    double zero = -0.0;
    if (magnitude < zero) return disabled_feature();
    if (-magnitude > zero) return disabled_feature();
    double value = __builtin_fabs(n);
    if (override_sign) value = -1.0;
    return (value < zero) + 2 * (magnitude >= zero);
}

static inline int disabled(int ignored) { return 0; }
/* Every write to order comes from a constant-returning helper. Even
   when the receiver stays out of line, the absent call must disappear. */
static inline int next_zero(unsigned *state, int n) { return 0; }
static __attribute__((noinline)) int order_cost(int n, unsigned order) {
    if (order) return disabled_feature();
    return n + 3;
}
static __attribute__((noinline)) int allocate_order(unsigned n) {
    int order = disabled(n);
    do {
        int cost = order_cost(n, order);
        if (!order) return cost;
        order = next_zero(&n, order);
    } while (++n < 20);
    return -1;
}
static __attribute__((noinline)) int any_order(unsigned order) { return order != 0; }
static __attribute__((noinline)) int variable_order(int n) {
    int order = disabled(n);
    if (n) order = 4;
    return any_order(order);
}

static inline int wrapper(int ignored) { return disabled(ignored); }
static inline void no_op(int *p, int side_effect) { }
static inline int *nothing(int n) { return (int *)0; }
static inline void dead_guard(int *p, int side_effect) {
    if (0 && side_effect) *p = disabled_feature();
}
static inline void *err_ptr(long error) { return (void *)error; }
static const _Bool enabled = 1;
static inline __attribute__((always_inline)) int rounded_order(unsigned long size) {
    if (__builtin_constant_p(size)) {
        if (!size) return 20;
        if (size < 4096) return 0;
        return 64 - __builtin_clzll(size - 1) - 12;
    }
    --size;
    size >>= 12;
    return size ? 32 - __builtin_clz(size) : 0;
}

// The EDX:EAX pair and four fixed inputs leave no general register.
// Use a memory input for both a named object and a computed value.
static volatile int other = 77;
static inline unsigned long long pressure(int n) {
    unsigned long long value;
    __asm__ volatile("addl %6, %%eax; addl %7, %%edx"
                     : "=A"(value)
                     : "A"(23ULL), "b"(1), "c"(2), "S"(3), "D"(4),
                       "rm"(other), "rm"(n + other) : "cc");
    return value;
}

static int check_guards(int n) {
    int use = disabled(n);
    do {
        if (n & 1) use = 0;
    } while (--n);
    if (use || !enabled || err_ptr(-2) == err_ptr(-19))
        return disabled_feature();
    if (rounded_order(32768) > 255u)
        return disabled_feature();
    dead_guard(absent_table, n++);
    volatile unsigned long z = 32768;
    return n + rounded_order(z);
}

static int via_stub(int n)
{
    int saved = wrapper(n++);
    if (saved || (wrapper(n++) && disabled_feature())) return -1;
    no_op(absent_table, n++);
    int *ptr;
    ptr = nothing(n++);
    if (ptr) {
        if (*ptr) goto out;
        return disabled_feature();
    out:
        return -2;
    }
    ptr = &n;
    return *ptr;
}

static __attribute__((noinline)) int dispatch(unsigned which)
{
    static void *const table[] = { &&left, &&right, &&left };
    goto *table[which];
left:
    return 11;
right:
    return 12;
}

static int from_label(int v)
{
    int x;
    if (v) goto inside;
    x = 0;
    if (x) {
        return disabled_feature();
    inside:
        return 7;
    }
    return x;
}

static __attribute__((noinline)) int asm_outputs(u64 v)
{
    // The byte output is produced after the two fixed input registers
    // have been consumed. The pair in eax:edx remains live.
    unsigned char same;
    unsigned high = v >> 32;
    __asm__ volatile("cmpl %%ebx,%%ecx; sete %0"
                     : "=q"(same), "+A"(v) : "b"((unsigned)v), "c"(high) : "cc");
    int output;
    int *ptr = &output;
    __asm__ volatile("movl $23,%0" : "=m"(*ptr)
                     : : "eax", "ebx", "ecx", "edx", "esi", "edi");
    return same + output + (v >> 32);
}

static inline void set_word(unsigned *addr, unsigned value)
{
    *addr = value;
}
static __attribute__((noinline)) int local_alias(void)
{
    unsigned a = 99, b = 2;
    unsigned *p = &a;
    set_word(p, b + 4);
    set_word(&b, *p + 5);
    return a + 10 * b;
}
static volatile unsigned dynamic_word;
static __attribute__((noinline)) int volatile_alias(void)
{
    unsigned a = 1;
    set_word(&a, dynamic_word);
    return a;
}

// Disabled kernel features can have linker symbols only when enabled.
extern char metadata_start[], metadata_end[];
static int touches;
static inline void *error_ptr(long code) { return (void *)code; }
static inline void *decode(int arg, void *data, unsigned len)
{
    void *result = (void *)0;
    int err;
    if (!0)
        return error_ptr(-2);
    err = arg + len;
    result = (char *)data + err;
    return result;
}

// Addressing a caller local for the first time while passing an inline
// argument must give it storage beyond the call. Unreachable declarations
// must not inflate an i386 kernel stack frame.
static inline __attribute__((always_inline)) void put_inline(volatile int *p, int v)
{
    *p = v;
}

static __attribute__((noinline)) int frame_test(int v)
{
    if (0) {
        volatile char unused[16384];
        unused[0] = 3;
    }
    volatile int first, second;
    put_inline(&first, v);
    put_inline(&second, v + 11);
    // These arrays do not overlap each other. Each overlaps both
    // caller locals, including through the nested block.
    for (int i = 0; i < 2; ++i) {
        unsigned char a[256];
        a[i] = i + 3;
        __asm__ volatile("" : "+m"(a));
        {
            unsigned char b[64];
            b[i] = 9;
            __asm__ volatile("" : "+m"(b));
            if (b[i] + a[i] != 12 + i) return 0;
        }
    }
    {
        unsigned char c[256];
        c[1] = 41;
        __asm__ volatile("" : "+m"(c));
        if (c[1] != 41) return 0;
    }
    unsigned sp;
    __asm__ volatile("movl %%esp,%0" : "=r"(sp));
    return (unsigned)__builtin_frame_address(0) - sp < 512 &&
           first == v && second == v + 11;
}

static inline __attribute__((always_inline)) void spill(int x)
{
    __asm__ volatile("" : "+m"(x));
}

// The assignment in the condition runs first. Its destination remains
// live when a helper at the start of the loop body needs its own slot.
static __attribute__((noinline)) int loop_slot(int n)
{
    int v;
    int sum = 0;
    while ((v = n--)) {
        spill(123);
        sum += v;
    }
    return sum;
}

static unsigned positive(int value) { return value > 0; }

int check(void)
{
    if (compare_sign(-2.0, 1) != 3 || compare_sign(-0.0, 0) != 2 ||
        compare_sign(__builtin_nan(""), 0) != 0) return 67;
    if (ranges(-2) || !ranges(-1) || !ranges(0) || !ranges(1) ||
        ranges(2) || ranges(0x7fffffff) || ranges(-0x7fffffff-1)) return 66;
    if (allocate_order(other) != 80 || !variable_order(other) || variable_order(0)) return 65;
    if (sum(5, 1, 5, 11, 23, 42) != 82) return 1;
    if (transform(73, 0x7071727374757677ULL, 39, 10) != 0x4b14dea46e38019fULL) return 2;
    struct result r = make(5, 9, 13);
    if (r.x != 6 || r.y != 11 || r.z != 16) return 3;
    if (take((struct args){19, 41}, 2) != 264) return 4;
    if (cdecl_test(5, 9) != 23) return 5;
    if (fast_test(1, 2, 3, 4) != 0x4321) return 6;
    if (use_ptr(rotate, 0x80000011) != 0x8c9) return 7;
    volatile u64 v = 0x100000008ULL;
    if (__builtin_clzll(v) != 31 || __builtin_ctzll(v) != 3) return 8;
    if (__builtin_bswap64(v) != 0x0800000001000000ULL) return 9;
    if (add_const(100, 13) != 113) return 10;
    unsigned lo, hi;
    __asm__("" : "=a"(lo), "=d"(hi) : "A"(v));
    if (lo != 8 || hi != 1) return 11;
    __asm__("" : "=A"(v) : "a"(hi), "d"(lo));
    if (v != 0x800000001ULL) return 12;
    if (scoped(1) != 2 || clean_count != 15) return 13;
    if (scoped(0) || clean_count != 30) return 14;
    if (large_range(v) || large_range(v >> 3) != 42) return 15;
    if (dynamic(13) != 153) return 16;
    struct bits { u64 a:11; long long b:37; u64 c:16; };
    volatile struct bits b = {777, -12345678912LL, 54321};
    if (b.a != 777 || b.b != -12345678912LL || b.c != 54321) return 17;
    b.b += 7;
    if (b.a != 777 || b.b != -12345678905LL || b.c != 54321) return 18;
    switch (sizeof(v)) {
    case 4: __asm__("invalid_unchosen_arm"); break;
    case 8: lo++;
    default: lo++;
    }
    if (lo != 10) return 19;
    if (override() != 73) return 20;
    volatile u64 high = 0xFFFFFFFFFFFFFFFBULL;
    u64 product;
    if (!__builtin_mul_overflow(high, 3ULL, &product) || product != 0xfffffffffffffff1ULL) return 21;
    signed char small;
    if (!__builtin_add_overflow(128u, 0, &small) || small != -128) return 22;
    if (via_stub(8) != 12) return 23;
    if (dispatch(0) != 11 || dispatch(1) != 12 || dispatch(2) != 11) return 24;
    if (from_label(0) || from_label(1) != 7) return 25;
    if (check_guards(3) != 4) return 26;
    if (pressure(1) != (78ULL << 32) + 100) return 27;
    if (mixed(1.25f, 3, 12.0, 2, -9, 4) != 40.25) return 28;
    if (fraction(7.5, 3) != -2.5f) return 29;
    if (roundtrip(0x8000000000001000ULL) != 0x8000000000001000ULL) return 30;
    volatile double z = -0.0;
    if (cmp(z, 0) != 41 || cmp(z / z, 0) != 66) return 31;
    if (cmp(3, 1) != 242 || cmp(-3, 1) != 206) return 32;
    volatile float f = -3.75f;
    if ((int)f != -3 || f++ != -3.75f || ++f != -1.75f) return 33;
    if (asm_outputs(0x700000007ULL) != 31 || asm_outputs(0x200000001ULL) != 25) return 34;
    struct __attribute__((packed)) timestamp { unsigned ns; u64 sec:48; unsigned char sig[2]; };
    volatile struct timestamp ts = { 12, 0xabcd12345678ULL, { 1, 2 } };
    ts.sec += 1;
    if (sizeof(ts) != 12 || ts.ns != 12 || ts.sec != 0xabcd12345679ULL ||
        ts.sig[0] != 1 || ts.sig[1] != 2) return 35;
    typedef unsigned vec __attribute__((vector_size(16)));
    union view { vec x; u64 pair[2]; } src = { .pair = { v, high } }, dst;
    dst.x = src.x;
    if (dst.pair[0] != v || dst.pair[1] != high) return 36;
    unsigned narrow;
    __asm__("" : "=A"(narrow) : "a"(lo), "d"(hi));
    if (narrow != lo) return 37;
    unsigned a = 1, c = 2, d = 3, e = 4, f1 = 5, g = 6;
    volatile unsigned char carry;
    __asm__ volatile("stc; setc %0" : "=mr"(carry), "+a"(a), "+b"(c),
                     "+c"(d), "+d"(e), "+S"(f1), "+D"(g) : : "cc");
    if (!carry || a + c + d + e + f1 + g != 21) return 38;
    int signed_word = 10;
    if (first_word(3, &signed_word, 5) != 53) return 39;
    dynamic_word = 12;
    if (local_alias() != 116 || volatile_alias() != 12) return 40;
    dynamic_word = 7;
    if (volatile_alias() != 7) return 41;
    if (decode(++touches, metadata_start, metadata_end - metadata_start) != (void *)-2 ||
        touches != 1) return 42;
    if (!frame_test(touches)) return 43;
    volatile long double x = 1.5L, y = 3.5L;
    if (extended(4, x, 2, y) != 0x1.0000000000000002p0L) return 44;
    if (extended_args(3, x, y, -2.75L) != 2.25L) return 45;
    if (x87_roundtrip(0xffffffffffffffffULL) != 0xffffffffffffffffULL) return 46;
    if (x++ != 1.5L || x != 2.5L || --x != 1.5L || !x) return 47;
    x = -0.0L;
    if (x || (_Bool)x || x != 0) return 48;
    x = __builtin_nanl("");
    if (!x || x == x || x < y || x >= y) return 49;
    cf a1 = twist_f(5, 1.5f + 2.0fi, 3);
    if (__real__ a1 != 3.5f || __imag__ a1 != -2.0f) return 50;
    cd a2 = twist_d(a1, 6);
    if (a2 != 2.5 + 2.0i) return 51;
    cl a3 = twist_l(2, a2);
    if (__real__ a3 != 0.5L || __imag__ a3 != 2.0L) return 52;
    if (loop_slot(4) != 10) return 53;
    int cells[3] = {11, 13, 15};
    int at = 0;
    __asm__ volatile ("incl %0" : "+r" (cells[at++]) : : "cc");
    if (at != 1 || cells[0] != 12 || cells[1] != 13) return 54;
    volatile unsigned char byte = 0;
    volatile unsigned short half = 0;
    volatile signed char sbyte = 127;
    if (--byte != 255 || --half != 65535 || ++sbyte != -128) return 55;
    if (byte++ != 255 || byte || ++half || --sbyte != 127) return 56;
    int cursor = 0, counts[3] = {1, 2, 3};
    positive((counts[cursor++] ^= 0));
    if (cursor != 1 || counts[0] != 1) return 57;
    counts[cursor++] += 1;
    if (!positive((cursor++, 3)) || cursor != 3 || counts[1] != 3) return 58;
    if (positive((cursor--, 0)) || cursor != 2) return 59;
    int ignored[8], used[8], observed[8];
    volatile int *alias = observed;
    int index;
    for (index = 0; index < 8; index++) ignored[index] = 7;
    if (index != 8) return 60;
    for (index = 0; index < 8; index++) used[index] = 11;
    for (index = 0; index < 8; index++) observed[index] = 13;
    if (used[5] != 11 || alias[2] != 13) return 61;
    int effects = 0;
    for (index = 0; index < 8; index++) ignored[index] = ++effects;
    int unused = ++effects;
    if (effects != 9) return 62;
    int unused_grid[2][3] = {{++effects}, {1, 2, 3}};
    if (effects != 10) return 63;
    // A prefix increment used as a condition must test the converted
    // result. Carry across two bytes as in a big-endian packet counter.
    unsigned char counter[] = { 0x7e, 0xff, 0xff };
    for (int i = 2; i >= 0; --i)
        if (++counter[i] != 0)
            break;
    if (counter[0] != 0x7f || counter[1] != 0 || counter[2] != 0) return 64;
    return 0;
}
#endif
