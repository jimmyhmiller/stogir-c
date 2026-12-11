// <stdint.h> (C11 §7.20) and <stdatomic.h> (§7.17) types and limits are the
// target's: the C library's and its platform compiler's, checked against
// Clang, which uses the C library's <stdint.h> where there is one.
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <wchar.h>

#define KIND(x) _Generic((x), signed char: "schar", unsigned char: "uchar", short: "short", \
  unsigned short: "ushort", int: "int", unsigned: "uint", long: "long", unsigned long: "ulong", \
  long long: "llong", unsigned long long: "ullong", default: "?")
#define SHOW(t) printf("%-15s %zu %s\n", #t, sizeof(t), KIND((t)0))
#define LIMIT(m) printf("%-16s %s %lld %llu\n", #m, KIND(m), (long long)(m), (unsigned long long)(m))

int main(void) {
  SHOW(int8_t); SHOW(int16_t); SHOW(int32_t); SHOW(int64_t);
  SHOW(uint8_t); SHOW(uint16_t); SHOW(uint32_t); SHOW(uint64_t);
  SHOW(int_least8_t); SHOW(int_least16_t); SHOW(int_least32_t); SHOW(int_least64_t);
  SHOW(uint_least8_t); SHOW(uint_least16_t); SHOW(uint_least32_t); SHOW(uint_least64_t);
  SHOW(int_fast8_t); SHOW(int_fast16_t); SHOW(int_fast32_t); SHOW(int_fast64_t);
  SHOW(uint_fast8_t); SHOW(uint_fast16_t); SHOW(uint_fast32_t); SHOW(uint_fast64_t);
  SHOW(intptr_t); SHOW(uintptr_t); SHOW(intmax_t); SHOW(uintmax_t);
  LIMIT(INT8_MIN); LIMIT(INT16_MIN); LIMIT(INT32_MIN); LIMIT(INT64_MIN);
  LIMIT(INT64_MAX); LIMIT(UINT32_MAX); LIMIT(UINT64_MAX);
  LIMIT(INT_FAST16_MIN); LIMIT(INT_FAST16_MAX); LIMIT(UINT_FAST16_MAX);
  LIMIT(INT_FAST32_MIN); LIMIT(INT_FAST32_MAX); LIMIT(UINT_FAST32_MAX);
  LIMIT(INT_LEAST64_MIN); LIMIT(UINT_LEAST64_MAX);
  LIMIT(INTPTR_MIN); LIMIT(UINTPTR_MAX); LIMIT(INTMAX_MIN); LIMIT(UINTMAX_MAX);
  LIMIT(PTRDIFF_MIN); LIMIT(SIZE_MAX); LIMIT(WCHAR_MIN); LIMIT(WCHAR_MAX);
  LIMIT(WINT_MIN); LIMIT(WINT_MAX); LIMIT(SIG_ATOMIC_MIN);
  LIMIT(INT64_C(5)); LIMIT(UINT64_C(5)); LIMIT(INTMAX_C(5)); LIMIT(UINT32_C(5));
  printf("lock-free %d %d %d %d %d %d %d %d %d %d\n", ATOMIC_BOOL_LOCK_FREE, ATOMIC_CHAR_LOCK_FREE,
         ATOMIC_CHAR16_T_LOCK_FREE, ATOMIC_CHAR32_T_LOCK_FREE, ATOMIC_WCHAR_T_LOCK_FREE,
         ATOMIC_SHORT_LOCK_FREE, ATOMIC_INT_LOCK_FREE, ATOMIC_LONG_LOCK_FREE, ATOMIC_LLONG_LOCK_FREE,
         ATOMIC_POINTER_LOCK_FREE);
  atomic_int_fast16_t f = 3;
  atomic_uint_least64_t g = 4;
  atomic_char32_t c = 5;
  atomic_wchar_t w = 6;
  printf("%zu %zu %zu %zu", sizeof f, sizeof g, sizeof c, sizeof w);
  printf(" %d %d %d\n", (int)atomic_is_lock_free(&f), (int)atomic_is_lock_free(&g), kill_dependency(7));
  return 0;
}
