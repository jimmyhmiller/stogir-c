/* Records made only to be given to a call by their value, and ones that only look it. */
#include <stdio.h>

typedef struct { int i[9]; } Ints;
typedef struct { char c; short s; int i; long l; float f; double d; unsigned char tail[3]; } Mixed;
typedef struct { double d[4]; } Doubles;

static int calls;
__attribute__((noinline)) long ints(int x, Ints r, int y) {
  long sum = x; for (int k = 0; k < 9; k++) sum = sum * 7 + r.i[k];
  r.i[x & 7] = 99; calls++; return sum * 7 + y + r.i[8];
}
__attribute__((noinline)) long mixed(Mixed m, long a, long b, long c, long d, long e, long f, long g, Doubles r) {
  return m.c + 3 * m.s + 5 * m.i + 7 * m.l + 11 * (long)(m.f * 2) + 13 * (long)(m.d * 4) + 17 * m.tail[0] + 19 * m.tail[2] +
    a + b + c + d + e + 23 * f + 29 * g + (long)(r.d[0] + 2 * r.d[1] + 3 * r.d[2] + 5 * r.d[3]);
}
__attribute__((noinline)) long two(Ints a, long between, Ints b) { return ints(1, a, 2) * 3 + between + ints(3, b, 4); }
__attribute__((noinline)) int next(int *at) { return ++*at; }

__attribute__((noinline)) long made(int x) {
  Ints r; for (int k = 0; k < 9; k++) r.i[k] = x + k * k;
  return ints(x, r, 5);
}
__attribute__((noinline)) long parts(int x, double d) {
  Mixed m; m.c = x; m.s = x * 3; m.i = x * 5; m.l = x * 7L; m.f = x + .5f; m.d = d; m.tail[0] = 200; m.tail[1] = 0; m.tail[2] = x;
  Doubles r = {{d, d + 1, d + 2, x}};
  return mixed(m, 1, 2, 3, 4, 5, x, 7, r);
}
/* Twice to one call, and to two calls one after the other. */
__attribute__((noinline)) long twice(int x) { Ints r = {{x, 2, 3, 4, 5, 6, 7, 8, x + 9}}; return two(r, x, r); }
__attribute__((noinline)) long again(int x) {
  Ints r = {{1, x, 3, 4, 5, 6, 7, 8, 9}};
  long first = ints(2, r, 3); r.i[4] = x; long second = ints(2, r, 3);
  return first * 5 + second + r.i[2];
}
/* Another call, which has arguments on the stack of its own, comes between the parts. */
__attribute__((noinline)) long between(int x) {
  Ints r; r.i[0] = x; r.i[1] = made(x); r.i[2] = next(&x); for (int k = 3; k < 9; k++) r.i[k] = next(&x);
  return ints(x, r, 1);
}
/* Some of it is written on one way only, or is read back, or its address is kept. */
__attribute__((noinline)) long some(int x) { Ints r = {{0}}; if (x > 3) r.i[5] = x; r.i[8] = r.i[5] + 1; return ints(x, r, 1); }
__attribute__((noinline)) long kept(int x) { static int *at; Ints r = {{x, 1, 2, 3, 4, 5, 6, 7, 8}}; at = &r.i[3]; long got = ints(x, r, 1); *at += x; return got + r.i[3]; }
/* A part from another record that is made at the same time, and a loop whose rounds each make one. */
__attribute__((noinline)) long crossed(int x) {
  Ints a, b;
  for (int k = 0; k < 9; k++) { a.i[k] = x + k; b.i[8 - k] = x - k; }
  a.i[0] = b.i[1]; return two(a, 6, b);
}
__attribute__((noinline)) long rounds(int n) {
  long sum = 0;
  for (int k = 0; k < n; k++) { Ints r = {{k, sum & 63, 2, k, 4, 5, k, 7, n}}; sum += ints(k & 3, r, k); }
  return sum;
}
__attribute__((noinline)) long down(int n, Ints r) {
  if (n == 0) return ints(0, r, 0);
  Ints next = {{r.i[8], r.i[0], r.i[1], r.i[2], r.i[3], r.i[4], r.i[5], r.i[6], r.i[7] + n}};
  return down(n - 1, next) + r.i[3];
}
/* Beside an object too large for the others to be placed after it. */
__attribute__((noinline)) void fill(char *big, int x) { big[0] = x; big[(17 << 20) - 1] = x + 1; }
__attribute__((noinline)) long beside(int x, int deep) {
  if (deep) { char big[17 << 20]; fill(big, x); Ints r = {{x, 1, 2, 3, 4, 5, 6, 7, big[(17 << 20) - 1]}}; return ints(x, r, 1) + big[0]; }
  return x;
}

int main(void) {
  for (int x = 0; x < 6; x++)
    printf("%ld %ld %ld %ld %ld %ld %ld %ld %ld\n", made(x), parts(x, x + .25), twice(x), again(x), between(x), some(x), kept(x), crossed(x), rounds(x * 3));
  Ints r = {{1, 2, 3, 4, 5, 6, 7, 8, 9}};
  printf("%ld %d\n", down(20, r), calls);
  printf("%ld\n", beside(5, 1));
  return 0;
}
