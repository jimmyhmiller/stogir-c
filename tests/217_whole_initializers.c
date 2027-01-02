/* Records, arrays and vectors whose values are all given, or all but some bytes, where the stack had other
   things before; lanes put into a vector one by one; and variables aligned to more than the stack is. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define APART __attribute__((noinline))
typedef int32_t v4i __attribute__((vector_size(16)));
typedef int8_t v16c __attribute__((vector_size(16)));
typedef double v4d __attribute__((vector_size(32)));
typedef int64_t v8l __attribute__((vector_size(64)));
static unsigned mixed = 2166136261u;
static void mix(const void *p, int n) { const unsigned char *b = p; for (int i = 0; i < n; i++) mixed = (mixed ^ b[i]) * 16777619u; }
static void say(const char *what) { printf("%s %08x\n", what, mixed); mixed = 2166136261u; }
/* What the stack holds before. */
APART static int spoil(int n) { volatile unsigned char old[600]; for (int i = 0; i < 600; i++) old[i] = 0xA5 + n; return old[n]; }

struct whole { int64_t a; int32_t b; int16_t c, d; };
struct inside { struct whole w; int32_t x[3]; int32_t last; };
struct bits { unsigned a : 3, b : 13, c : 16; unsigned d; };
struct ends { int64_t a; int32_t b; int32_t c[5]; };
APART static void wholes(int64_t a, int b) {
  spoil(1);
  struct whole w = {a, b, (int16_t)b, 7};
  struct inside i = {{b, 1, 2, (int16_t)a}, {b, b + 1, b + 2}, 9};
  struct bits t = {b, b, b, 3};
  int grid[2][3] = {{1, b, 3}, {b, 5, 6}};
  mix(&w, sizeof w); mix(&i, sizeof i); mix(&t, sizeof t); mix(grid, sizeof grid);
  say("all given");
}
APART static void parts(int64_t a, int b) {
  spoil(2);
  struct ends e = {a, b, {b, b}};
  struct inside i = {.x = {[1] = b}, .last = 4};
  struct bits t = {.b = b};
  struct whole w = {.b = b, .a = a};
  int row[9] = {1, [4] = b};
  char text[12] = "abc";
  mix(&e, sizeof e); mix(&i, sizeof i); mix(&t, sizeof t); mix(&w, sizeof w); mix(row, sizeof row); mix(text, sizeof text);
  say("some given");
}
APART static void twice(int64_t a, int b) {
  spoil(3);
  /* The later of two values of one place, and a value that reads the other variable. */
  struct whole w = {.a = a, .b = 1, .b = b, .c = 3, .d = 4}, v = {w.b, (int)w.a, w.d, w.c};
  mix(&w, sizeof w); mix(&v, sizeof v);
  long double x[2] = {a, b}; double y[2] = {(double)x[0], (double)x[1]};
  mix(y, sizeof y);
  say("given twice");
}
APART static void lanes(int a, double d) {
  spoil(4);
  v4i i = {a, a + 1, a + 2, a + 3}, few = {a, a};
  v16c c = {a, 1, 2, 3, 4, a, 6, 7, 8, 9, a, 11, 12, 13, 14, a};
  v4d f = {d, 2 * d, 3 * d, 4 * d}, one = {d};
  v8l l = {a, 1, a, 3, a, 5, a, 7};
  mix(&i, 16); mix(&few, 16); mix(&c, 16); mix(&f, 32); mix(&one, 32); mix(&l, 64);
  i[2] = 5; i[a & 3] = a; c[15] = c[0] + 1; c[a & 15] = 99; f[3] = f[0]; f[a & 3] = 1.5; l[7] = l[a & 7];
  for (int k = 0; k < 8; k++) l[k] += k * a;
  mix(&i, 16); mix(&c, 16); mix(&f, 32); mix(&l, 64);
  say("lanes");
}
static int64_t off;
APART static int64_t level(int n, int64_t a) {
  char odd[3] = {(char)n, 1, 2};
  _Alignas(64) int64_t row[8] = {a, n, a, n, a, n, a, n};
  _Alignas(32) char text[40] = {(char)n};
  _Alignas(128) struct whole w = {a, n, 1, 2};
  off |= ((uintptr_t)row & 63) | ((uintptr_t)text & 31) | ((uintptr_t)&w & 127);
  if (n) row[n & 7] += level(n - 1, a * 3 + n);
  mix(odd, 3); mix(row, sizeof row); mix(text, sizeof text); mix(&w, sizeof w);
  return row[n & 7] + w.b + text[0] + odd[0];
}
int main(void) {
  for (int k = 1; k < 4; k++) {
    wholes(k * 0x0102030405060708, 1000 * k + 3);
    parts(k * 0x0102030405060708, 1000 * k + 3);
    twice(k * 77777777777, -k);
    lanes(k * 5, k * 0.75);
  }
  printf("%lld", (long long)level(9, 5));
  printf(" %lld\n", (long long)off);
  say("aligned");
  return 0;
}
