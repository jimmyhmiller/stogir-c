#include <stdbool.h>
#include <stddef.h>
#include <stdarg.h>
#include <float.h>
#include <limits.h>
#include <stdint.h>
#include <fenv.h>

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
static_assert(alignof(int) == _Alignof(int));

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
    int *p = nullptr;
    if (p || p != nullptr || zero) return 5;
    if (!__builtin_issignaling(snan) || __builtin_issignaling(NAN)) return 6;
    feclearexcept(FE_ALL_EXCEPT);
    snan += snan;
    if (!fetestexcept(FE_INVALID)) return 7;
    return check(count);
}
