#include <stdbool.h>
#include <stddef.h>
#include <stdarg.h>
#include <float.h>
#include <limits.h>
#include <stdint.h>
#include <fenv.h>

enum wide {
    small = 1,
    last_signed = INT_MAX,
    next_signed,
    signed_in_list = (typeof(next_signed))-1 < 0,
    last_unsigned = UINT_MAX,
    next_unsigned,
    unsigned_in_list = (typeof(next_unsigned))-1 > 0,
    explicit_wide = 1LL << 40,
    long_long_in_list = _Generic(explicit_wide, long long: 1, default: 0)
};
static_assert(signed_in_list && unsigned_in_list && long_long_in_list);
static_assert(next_signed == (long long)INT_MAX + 1 && next_unsigned == (long long)UINT_MAX + 1);
static_assert(_Generic(small, enum wide: 1, default: 0));

typedef int aligned_word __attribute__((aligned(16)));
typedef int aligned_word __attribute__((aligned(32)));
typedef int aligned_word __attribute__((aligned(8)));
typedef int aligned_word;
static_assert(alignof(aligned_word) == 32);

// A 64-bit operation followed by conversion back to the destination.
static int update_word(unsigned *ptr, unsigned long long mask)
{
    if ((*ptr |= small) != 7) return 1;
    if ((*ptr += mask) != 9) return 2;
    if ((*ptr *= mask) != 18) return 3;
    if ((*ptr ^= mask) != 16) return 4;
    if ((*ptr -= mask) != 14) return 5;
    if ((*ptr &= mask) != 2) return 6;
    bool b = false;
    b |= mask & ~0xffffffffULL;
    if (!b) return 7;
    *ptr /= mask;
    return *ptr != 0;
}

static_assert(BOOL_WIDTH == 1 && SCHAR_WIDTH == CHAR_BIT);
static_assert(LONG_WIDTH == sizeof(long) * CHAR_BIT && LLONG_WIDTH == 64);
static_assert(UINT_FAST16_WIDTH == sizeof(uint_fast16_t) * CHAR_BIT);
static_assert(INTPTR_WIDTH == sizeof(intptr_t) * CHAR_BIT);
static_assert(SIZE_WIDTH == sizeof(size_t) * CHAR_BIT);
static_assert(_Generic(nullptr, nullptr_t: 1, void *: 0));
static_assert(_Generic(true, bool: 1));
static_assert(sizeof(nullptr_t) == sizeof(void *));
static_assert(0x1'ff == 511 && 1'23'45 == 12345);
static_assert(_Generic(u8'x', unsigned char: 1, default: 0));
static_assert(u8'\xff' == 255);
static_assert(_Generic(u8"x", unsigned char *: 1, default: 0));
static_assert(_Generic("a" u8"b", unsigned char *: 1, default: 0));
static_assert(_Generic("a", char *: 1, default: 0));
static_assert(__has_c_attribute(fallthrough) == 201910L);
static_assert(__has_c_attribute(deprecated) == 201904L);
static_assert(__has_c_attribute(_Noreturn) == 202202L);
static_assert(__has_c_attribute(__gnu__::__packed__));
struct [[gnu::packed]] packed_word { char c; int i; };
struct [[other::packed]] ordinary_word { char c; int i; };
struct [[packed]] unscoped_word { char c; int i; };
struct packed_member { char c; int data [[gnu::packed]] [2]; };
static_assert(sizeof(struct packed_word) == 1 + sizeof(int));
static_assert(sizeof(struct ordinary_word) == 2 * sizeof(int));
static_assert(sizeof(struct unscoped_word) == 2 * sizeof(int));
static_assert(sizeof(struct packed_member) == 1 + 2 * sizeof(int));
static_assert(alignof(int) == _Alignof(int));

static int matrix [[]] [2] [[]] [3] [[]];
static_assert(sizeof(matrix[1]) == 3 * sizeof(int));
static int *[[]] const *[[]] unused_pointer [[maybe_unused]];

static int attrs [[gnu::noinline]] ([[maybe_unused]] int n, int a [[]] [2][3]) [[]]
{
    [[]] int result = 1;
    [[maybe_unused]] int (*f [[]]) ([[maybe_unused]] int) = nullptr;
    [[]] switch (n) {
        [[]] case 3: a[1][2] = n; [[fallthrough]];
        [[]] default: result += a[1][2];
    }
    [[]] if (result == 4) [[]] goto done;
    [[]] { return 1; }
    [[]] done: __attribute__((unused)) (void)0;
    [[maybe_unused]] finish: [[maybe_unused]] int status = 0;
    return status;
    last: __attribute__((unused))
}

static auto count = 5u;
[[maybe_unused]] static typeof_unqual(count) zero;
static volatile float snan = FLT_SNAN;

static int sum(...)
{
    va_list ap;
    va_start(ap);
    int x = va_arg(ap, int);
    double y = va_arg(ap, double);
    va_end(ap);
    return x + y;
}

static int *persistent(void)
{
    return &(static int){ 17 };
}

static int check(int n)
{
    int bound = 1;
    typeof_unqual(int (*)[++bound]) q = nullptr;
    if (sizeof(*q) != 2 * sizeof(int)) return 8;
    if (sizeof(typeof(int (*)[++bound])) != sizeof(void *) || bound != 2) return 9;
    volatile int v[n] = {};
    for (int i = 0; i < n; ++i)
        if (v[i] != 0) return 1;
    goto tag;
tag:
    auto p = persistent();
    if (*p != 17) return 2;
    *p += 2;
    if (persistent() != p || *p != 19) return 3;
    if (sum(16, 25.0) != 41) return 4;
    return 0;
}

int main(void)
{
    unsigned x = 6;
    if (update_word(&x, 0x100000002ULL)) return 11;
    int *p = nullptr;
    if (p || p != nullptr || zero) return 5;
    if (!__builtin_issignaling(snan) || __builtin_issignaling(NAN)) return 6;
    feclearexcept(FE_ALL_EXCEPT);
    snan += snan;
    if (!fetestexcept(FE_INVALID)) return 7;
    if (attrs(3, matrix)) return 10;
    return check(count);
}
