// Test 09: Edge-case arithmetic, 64-bit unsigned, IEEE-754 NaN/-0/inf, uint64<->double,
// __int128, single-evaluation compound assign, _Bool ++, Duff's device, negative switch cases.
#include <stdint.h>
#include <stdbool.h>
#include <limits.h>

static int g_side_calls = 0;
static int side_idx(void) {
  g_side_calls++;
  return 1;
}

static void duff_copy(int *to, const int *from, int count) {
  int n = (count + 3) / 4;
  switch (count % 4) {
    case 0: do { *to++ = *from++;
    case 3:      *to++ = *from++;
    case 2:      *to++ = *from++;
    case 1:      *to++ = *from++;
            } while (--n > 0);
  }
}

static int neg_switch(int x) {
  switch (x) {
    case -10: return 100;
    case -1:  return 200;
    case 0:   return 300;
    default:  return 400;
  }
}

int main(void) {
  // 64-bit unsigned arithmetic, division, remainder, logical right shift
  uint64_t umax = 0xffffffffffffffffULL;
  if (umax / 3ULL != 6148914691236517205ULL) return 1;
  if (umax % 3ULL != 0ULL) return 2;
  if ((0x8000000000000000ULL >> 63) != 1ULL) return 3;
  if (!(umax > 1ULL)) return 4;
  if (umax < 1ULL) return 5;

  // Narrow integer signedness casts
  if ((signed char)0xff != -1) return 6;
  if ((unsigned char)-1 != 255) return 7;
  if ((short)0x8000 != -32768) return 8;
  if ((unsigned short)-1 != 65535) return 9;

  // IEEE-754 NaN semantics (unordered comparisons must be false, != must be true)
  volatile double z = 0.0;
  double nanv = z / z;
  if (nanv == nanv) return 10;
  if (!(nanv != nanv)) return 11;
  if (nanv < 1.0 || nanv <= 1.0 || nanv > 1.0 || nanv >= 1.0) return 12;

  // -0.0 == +0.0
  double negz = -0.0;
  if (!(negz == 0.0)) return 13;

  // uint64_t > INT64_MAX <-> double conversion
  uint64_t big_u = (1ULL << 63) + 4096ULL;
  double big_d = (double)big_u;
  uint64_t back_u = (uint64_t)big_d;
  if (back_u != big_u) return 14;

  // __int128 arithmetic
  __int128 a128 = ((__int128)1 << 70) + 12345;
  __int128 b128 = ((__int128)1 << 70) + 10000;
  if ((long long)(a128 - b128) != 2345) return 15;
  unsigned __int128 u128 = ((unsigned __int128)1 << 100) / ((unsigned __int128)1 << 90);
  if ((long long)u128 != 1024) return 16;

  // Compound assignment evaluates LHS address ONCE
  int arr[3] = { 10, 20, 30 };
  arr[side_idx()] += 5;
  if (g_side_calls != 1 || arr[1] != 25) return 17;

  // _Bool increment saturates to 1 (C11 6.5.2.4)
  _Bool bf = 0;
  bf++;
  bf++;
  if (bf != 1) return 18;
  bf--;
  if (bf != 0) return 19;

  // Duff's device
  int src[7] = { 1, 2, 3, 4, 5, 6, 7 };
  int dst[7] = { 0 };
  duff_copy(dst, src, 7);
  for (int i = 0; i < 7; i++) {
    if (dst[i] != src[i]) return 20 + i;
  }

  // Negative switch cases
  if (neg_switch(-10) != 100 || neg_switch(-1) != 200 || neg_switch(0) != 300 || neg_switch(5) != 400) return 30;

  return 0;
}
