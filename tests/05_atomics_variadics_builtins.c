// Test 05: C11 Atomics (<stdatomic.h>), compiler builtins, and variadic functions (<stdarg.h>).
#include <stdatomic.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdbool.h>

static int va_sum(int n, ...) {
  va_list ap;
  va_start(ap, n);
  int total = 0;
  for (int i = 0; i < n; i++) {
    total += va_arg(ap, int);
  }
  va_end(ap);
  return total;
}

static double va_mix(int tag, ...) {
  va_list ap, cp;
  va_start(ap, tag);
  va_copy(cp, ap);
  int a = va_arg(ap, int);
  double b = va_arg(ap, double);
  long c = va_arg(ap, long);
  int a2 = va_arg(cp, int);
  va_end(cp);
  va_end(ap);
  return (double)(tag + a + a2 + c) + b;
}

int main(void) {
  // Variadics
  if (va_sum(5, 10, 20, 30, 40, 50) != 150) return 1;
  double m = va_mix(1, 10, 2.5, 100L);
  if (m != 123.5) return 2;

  // C11 Atomics
  atomic_int ai;
  atomic_init(&ai, 10);
  if (atomic_load(&ai) != 10) return 3;
  atomic_store(&ai, 25);
  if (atomic_load(&ai) != 25) return 4;
  int prev = atomic_fetch_add(&ai, 15);
  if (prev != 25 || atomic_load(&ai) != 40) return 5;
  prev = atomic_fetch_sub(&ai, 10);
  if (prev != 40 || atomic_load(&ai) != 30) return 6;
  prev = atomic_exchange(&ai, 99);
  if (prev != 30 || atomic_load(&ai) != 99) return 7;

  int expected = 50;
  if (atomic_compare_exchange_strong(&ai, &expected, 123)) return 8;
  if (expected != 99) return 9;
  if (!atomic_compare_exchange_strong(&ai, &expected, 123)) return 10;
  if (atomic_load(&ai) != 123) return 11;

  atomic_flag fl = ATOMIC_FLAG_INIT;
  if (atomic_flag_test_and_set(&fl)) return 12;
  if (!atomic_flag_test_and_set(&fl)) return 13;
  atomic_flag_clear(&fl);
  if (atomic_flag_test_and_set(&fl)) return 14;
  atomic_thread_fence(memory_order_seq_cst);
  int order = memory_order_relaxed;
  atomic_signal_fence(order++);
  atomic_thread_fence(order++);
  if (order != memory_order_relaxed + 2) return 61;

  // Builtins
  if (__builtin_clz(1U) != 31) return 15;
  if (__builtin_ctz(8U) != 3) return 16;
  if (__builtin_popcount(0x5555U) != 8) return 17;
  if (__builtin_bswap32(0x12345678U) != 0x78563412U) return 18;
  if (__builtin_bswap64(0x0102030405060708ULL) != 0x0807060504030201ULL) return 19;

  int ov_res = 0;
  if (__builtin_add_overflow(10, 20, &ov_res) || ov_res != 30) return 20;
  if (!__builtin_add_overflow(2147483647, 1, &ov_res)) return 21;

  return 0;
}
