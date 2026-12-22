// Functions that ask for an alignment, between ones that do not: each starts at a
// multiple of it, whatever size of code is asked for.
#include <stdint.h>
#include <stdio.h>

__attribute__((noinline)) int plain(int x) { return x + 1; }
__attribute__((noinline, aligned(64))) int by_line(int x) { return x * 3; }
__attribute__((noinline)) int between(int x) { return x - 7; }
__attribute__((noinline, aligned(16))) int by_sixteen(int x) { return x ^ 5; }
__attribute__((noinline)) int after(int x) { return x | 9; }
int declared(int x) __attribute__((aligned(256)));
__attribute__((noinline)) int declared(int x) { return x & 6; }

typedef int (*fn)(int);

int main(void) {
  fn volatile at[] = {plain, by_line, between, by_sixteen, after, declared};
  static const unsigned bytes[] = {1, 64, 1, 16, 1, 256};
  for (int i = 0; i < 6; i++)
    printf("%d %d\n", at[i](i + 10), (int)((uintptr_t)at[i] % bytes[i]));
  return 0;
}
