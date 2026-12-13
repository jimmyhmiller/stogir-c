#include <stddef.h>
#include <stdint.h>

#define SAME(expr, T) __builtin_types_compatible_p(__typeof__(expr), T)
#define LIMITS(N) \
    _Static_assert(__INT##N##_MAX__ == INT##N##_MAX, "signed range"); \
    _Static_assert(__UINT##N##_MAX__ == UINT##N##_MAX, "unsigned range"); \
    _Static_assert(__INT_LEAST##N##_MAX__ == INT_LEAST##N##_MAX, "least"); \
    _Static_assert(__UINT_FAST##N##_MAX__ == UINT_FAST##N##_MAX, "fast"); \
    _Static_assert(SAME(__INT##N##_C(1), __typeof__(+((int_least##N##_t)1))), "signed type"); \
    _Static_assert(SAME(__UINT##N##_C(1), __typeof__(+((uint_least##N##_t)1))), "unsigned type")
LIMITS(8);
LIMITS(16);
LIMITS(32);
LIMITS(64);
_Static_assert(SAME(__INTMAX_C(1), intmax_t), "intmax_t");
_Static_assert(SAME(__UINTMAX_C(1), uintmax_t), "uintmax_t");
_Static_assert(SAME(L'a', wchar_t) && SAME(L"ab"[0], wchar_t), "wide literal");
_Static_assert(__WCHAR_WIDTH__ == sizeof(wchar_t) * 8, "wchar_t width");
_Static_assert(WCHAR_MIN == __WCHAR_MIN__ && WCHAR_MAX == __WCHAR_MAX__, "wchar_t limits");
_Static_assert(SAME((__float80)0, long double), "x87 type");
#if __PIC__ != WANT_PIC || __pic__ != WANT_PIC || __PIE__ != WANT_PIE || __pie__ != WANT_PIE
#error unexpected position-independent code macros
#endif
int main(void) { return __UINT32_C(0xffffffff) != __UINT32_MAX__; }
