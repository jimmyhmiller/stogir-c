/* Inlining as attributes ask: a noinline or weak function stays a call even
   when it is small, an always_inline one is inlined even when it is large. */
#include <stdio.h>

static __attribute__((noinline)) int slow_path(int x) { return x * 3 + 1; }

__attribute__((weak)) int weak_hook(int x) { return x + 7; }

static inline __attribute__((always_inline)) int forced(int x) {
  int s = 0;
  if (x > 1) s += x * 2; else s -= x;
  if (x > 2) s += x * 3; else s -= x * 2;
  if (x > 3) s += x * 4; else s -= x * 3;
  if (x > 4) s += x * 5; else s -= x * 4;
  if (x > 5) s += x * 6; else s -= x * 5;
  if (x > 6) s += x * 7; else s -= x * 6;
  if (x > 7) s += x * 8; else s -= x * 7;
  if (x > 8) s += x * 9; else s -= x * 8;
  if (x > 9) s += x * 10; else s -= x * 9;
  if (x > 10) s += x * 11; else s -= x * 10;
  if (x > 11) s += x * 12; else s -= x * 11;
  if (x > 12) s += x * 13; else s -= x * 12;
  return s;
}

int use_slow(int x) { return slow_path(x) + 2; }
int use_weak(int x) { return weak_hook(x) * 2; }
int use_forced(int x) { return forced(x) + forced(x + 1); }

int main(void) {
  printf("%d %d %d\n", use_slow(4), use_weak(5), use_forced(6));
  return 0;
}
