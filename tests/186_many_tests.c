/* What only some rounds of a loop do, with more and more tests on the way to it: each of them
   has to count, however many there are. Each loop is gone through with all of them so, and with
   each one in turn not so, for all rounds and for some. */
#include <stdio.h>
#include <string.h>

#define N 64
static int out[N], in[12][N];
static unsigned char few[N];

#define T(k) if (in[k][i] != k)
#define S(k) if (s[k] != k)

#define STORES(name, tests, type) \
  __attribute__((noinline)) static void name(type *restrict o, int n) { for (int i = 0; i < n; i++) { tests o[i] = 7; } }
#define SAME(name, tests) \
  __attribute__((noinline)) static void name(int *restrict o, const int *restrict s, int n) { for (int i = 0; i < n; i++) { tests o[i] = 7; } }
#define CHOSEN(name, tests) \
  __attribute__((noinline)) static int name(int n) { int sum = 0; for (int i = 0; i < n; i++) { int x = 1; tests x = 5; sum += x * i; } return sum; }
#define EITHER(name, tests) \
  __attribute__((noinline)) static void name(int *restrict o, int n) { for (int i = 0; i < n; i++) { int x = 1; if (in[11][i] > 100) { tests x = 5; } else x = in[0][i]; o[i] = x; } }

#define T6 T(0) T(1) T(2) T(3) T(4) T(5)
#define T7 T6 T(6)
#define T8 T7 T(7)
#define T9 T8 T(8)
#define T10 T9 T(9)
#define T11 T10 T(10)
#define T12 T11 T(11)
#define S6 S(0) S(1) S(2) S(3) S(4) S(5)
#define S7 S6 S(6)
#define S8 S7 S(7)
#define S9 S8 S(8)
#define S10 S9 S(9)
#define S11 S10 S(10)
#define S12 S11 S(11)

STORES(w6, T6, int) STORES(w7, T7, int) STORES(w8, T8, int) STORES(w9, T9, int) STORES(w10, T10, int) STORES(w12, T12, int)
STORES(b8, T8, unsigned char) STORES(b9, T9, unsigned char) STORES(b12, T12, unsigned char)
SAME(s6, S6) SAME(s7, S7) SAME(s8, S8) SAME(s9, S9) SAME(s10, S10) SAME(s12, S12)
CHOSEN(c6, T6) CHOSEN(c7, T7) CHOSEN(c8, T8) CHOSEN(c9, T9) CHOSEN(c10, T10) CHOSEN(c12, T12)
EITHER(e6, T6) EITHER(e7, T7) EITHER(e8, T8) EITHER(e9, T9) EITHER(e11, T11)

static int failures;
static void expect(const char *what, int tests, int off, int round, int got, int want) {
  if (got != want && failures++ < 20) printf("%s %d, test %d not so: round %d gives %d, not %d\n", what, tests, off, round, got, want);
}

/* Whether round i passes the first `tests`. */
static int passes(int i, int tests) {
  for (int k = 0; k < tests; k++) if (in[k][i] == k) return 0;
  return 1;
}

static void stores(void (*f)(int *restrict, int), int tests, int off) {
  for (int i = 0; i < N; i++) out[i] = -i;
  f(out, N);
  for (int i = 0; i < N; i++) expect("words", tests, off, i, out[i], passes(i, tests) ? 7 : -i);
}
static void bytes(void (*f)(unsigned char *restrict, int), int tests, int off) {
  for (int i = 0; i < N; i++) few[i] = i + 100;
  f(few, N);
  for (int i = 0; i < N; i++) expect("bytes", tests, off, i, few[i], passes(i, tests) ? 7 : i + 100);
}
static void same(void (*f)(int *restrict, const int *restrict, int), int tests, int off) {
  int s[12];
  for (int k = 0; k < 12; k++) s[k] = k == off ? k : 50;
  for (int i = 0; i < N; i++) out[i] = -i;
  f(out, s, N);
  for (int i = 0; i < N; i++) expect("the same in all", tests, off, i, out[i], off < 0 || off >= tests ? 7 : -i);
}
static void chosen(int (*f)(int), int tests, int off) {
  int want = 0;
  for (int i = 0; i < N; i++) want += (passes(i, tests) ? 5 : 1) * i;
  expect("chosen", tests, off, 0, f(N), want);
}
static void either(void (*f)(int *restrict, int), int tests, int off) {
  f(out, N);
  for (int i = 0; i < N; i++) expect("either", tests, off, i, out[i], in[11][i] > 100 ? (passes(i, tests) ? 5 : 1) : in[0][i]);
}

int main(void) {
  for (int some = 0; some < 2; some++)
    for (int off = -1; off < 12; off++) {
      for (int k = 0; k < 12; k++)
        for (int i = 0; i < N; i++) in[k][i] = k == off && (!some || i % 3 == 1) ? k : 90 + (i * 7 + k) % 40;
      stores(w6, 6, off); stores(w7, 7, off); stores(w8, 8, off); stores(w9, 9, off); stores(w10, 10, off); stores(w12, 12, off);
      bytes(b8, 8, off); bytes(b9, 9, off); bytes(b12, 12, off);
      same(s6, 6, off); same(s7, 7, off); same(s8, 8, off); same(s9, 9, off); same(s10, 10, off); same(s12, 12, off);
      chosen(c6, 6, off); chosen(c7, 7, off); chosen(c8, 8, off); chosen(c9, 9, off); chosen(c10, 10, off); chosen(c12, 12, off);
      either(e6, 6, off); either(e7, 7, off); either(e8, 8, off); either(e9, 9, off); either(e11, 11, off);
    }
  printf("%d failures\n", failures);
  return failures != 0;
}
