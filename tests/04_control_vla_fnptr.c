// Test 04: Control flow (if/else, loops, switch/fallthrough/Duff, goto, VLAs,
// function pointers, complex declarators, static locals, statement expressions).
#include <stddef.h>

static int fib(int n) {
  if (n <= 1) return n;
  return fib(n - 1) + fib(n - 2);
}

static int apply_op(int (*fn)(int, int), int a, int b) {
  return fn(a, b);
}

static int add_fn(int a, int b) { return a + b; }
static int mul_fn(int a, int b) { return a * b; }

// Complex declarator: function returning pointer to function(int, int) -> int
static int (*pick_op(int which))(int, int) {
  return which ? add_fn : mul_fn;
}

static int counter(void) {
  static int c = 10;
  c += 5;
  return c;
}

static int vla_sum(int n) {
  int arr[n];
  for (int i = 0; i < n; i++) arr[i] = i + 1;
  int s = 0;
  for (int i = 0; i < n; i++) s += arr[i];
  return s;
}

static int switch_test(int x) {
  int acc = 0;
  switch (x) {
    case 0: acc += 1; // intentional fallthrough
    case 1: acc += 2; break;
    case 2 ... 5: acc = x * 10; break;
    default: acc = -1; break;
  }
  return acc;
}

int main(void) {
  if (fib(10) != 55) return 1;
  if (apply_op(add_fn, 3, 4) != 7) return 2;
  if (apply_op(mul_fn, 3, 4) != 12) return 3;
  if (pick_op(1)(5, 6) != 11) return 4;
  if (pick_op(0)(5, 6) != 30) return 5;

  // Static local persists across calls
  if (counter() != 15 || counter() != 20 || counter() != 25) return 6;

  // VLAs
  if (vla_sum(10) != 55 || vla_sum(100) != 5050) return 7;

  // Switch with fallthrough and GNU ranges
  if (switch_test(0) != 3) return 8;
  if (switch_test(1) != 2) return 9;
  if (switch_test(4) != 40) return 10;
  if (switch_test(99) != -1) return 11;

  // Loops: while, do-while, for, break, continue, goto
  int sum = 0;
  for (int i = 0; i < 20; i++) {
    if (i % 2 == 0) continue;
    if (i > 11) break;
    sum += i;
  }
  if (sum != 1 + 3 + 5 + 7 + 9 + 11) return 12;

  int dw = 0;
  do { dw++; } while (dw < 5);
  if (dw != 5) return 13;

  int g = 0;
  goto skip;
  g = 999;
skip:
  if (g != 0) return 14;

  // GNU statement expression
  int se = ({ int a = 7; int b = 8; a * b + 1; });
  if (se != 57) return 15;

  // Pointer arithmetic & subtraction
  int nums[5] = { 10, 20, 30, 40, 50 };
  int *p1 = &nums[1];
  int *p4 = &nums[4];
  if (p4 - p1 != 3) return 16;
  if (*(p1 + 2) != 40) return 17;
  if (2[nums] != 30) return 18; // C11 a[b] == b[a]

  return 0;
}
