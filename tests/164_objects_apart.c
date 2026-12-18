#include <stdio.h>

// Objects of different names are apart, unless one is said to be another.
extern int declared[4];
int tentative[4];
int defined = 3;
static int own[8];
short shorts[8];
__attribute__((weak)) int maybe = 4;

__attribute__((noinline)) static int both(int i, int v) {
  defined = 5;
  tentative[i] = v;
  declared[i] = v + 1;
  own[i] = v + 2;
  shorts[i] = (short)(v + 3);
  return defined + tentative[i] + declared[i] * 10 + own[i] * 100 + shorts[i] * 1000;
}

// Through a pointer it may be any of them.
__attribute__((noinline)) static int through(int *p) {
  defined = 1;
  *p = 2;
  int first = defined;
  own[2] = 1;
  *p = 7;
  return first * 100 + own[2];
}

__attribute__((noinline)) static int weakly(int v) {
  maybe = 1;
  defined = v;
  return maybe + defined;
}

// What a loop adds to may be kept out of memory only if what it writes is apart.
int total, calls;
int *anywhere = &total;
__attribute__((noinline)) static void sums(int n) {
  for (int i = 0; i < n; i++) {
    tentative[i & 3] = i;
    total += tentative[(i + 1) & 3];
    calls++;
  }
}
__attribute__((noinline)) static void sums_through(int n) {
  for (int i = 0; i < n; i++) {
    total += i;
    *anywhere = *anywhere ^ 5;
    calls++;
  }
}

int declared[4];

int main(void) {
  printf("%d\n", both(2, 40));
  printf("%d %d\n", through(&defined), through(&own[2]));
  printf("%d\n", weakly(9));
  sums(11);
  printf("%d %d\n", total, calls);
  sums_through(7);
  printf("%d %d\n", total, calls);
  anywhere = &calls;
  sums_through(7);
  printf("%d %d\n", total, calls);
  return 0;
}
