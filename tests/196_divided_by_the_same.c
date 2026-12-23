#define _GNU_SOURCE
#include <stdio.h>
#include <string.h>
#include <limits.h>
#include <signal.h>
#include <setjmp.h>
/* Divisions of words by what is the same in each round of a loop. */
#define KEEP __attribute__((noinline))
#define FORM(name, T, U, OP, R) \
KEEP void name(int n, U by, R *restrict r, const T *restrict a) { for (int i = 0; i < n; i++) r[i] = (R)(a[i] OP by); } \
KEEP void name##_0(int n, U by, R *restrict r, const T *restrict a) { for (int i = 0; i < n; i++) { volatile U b = by; r[i] = (R)(a[i] OP b); } }
FORM(q, int, int, /, int) FORM(m, int, int, %, int) FORM(uq, unsigned, unsigned, /, unsigned) FORM(um, unsigned, unsigned, %, unsigned)
FORM(md, int, int, %, double) FORM(qf, int, int, /, float) FORM(ql, int, int, /, long) FORM(ms, short, int, %, short)
FORM(uh, unsigned short, unsigned, /, unsigned) FORM(ub, unsigned char, unsigned, %, unsigned long) FORM(sq, short, short, /, int)
FORM(bq, signed char, signed char, /, signed char) FORM(bm, unsigned char, unsigned char, %, unsigned char) FORM(hq, unsigned short, unsigned short, /, unsigned short) FORM(hm, short, short, %, short)
FORM(lq, long, long, /, long) FORM(lm, long, long, %, long) FORM(uq8, unsigned long, unsigned long, /, unsigned long) FORM(um8, unsigned long, unsigned long, %, unsigned long) FORM(li, int, long, %, int)
KEEP void both(int n, int d, int e, int *restrict r, int *restrict s, const int *restrict a) { for (int i = 0; i < n; i++) { r[i] = (int)((unsigned)(a[i] / d) + i % e); s[i] = a[i] % d; } }
KEEP void both_0(int n, int d, int e, int *restrict r, int *restrict s, const int *restrict a) { for (int i = 0; i < n; i++) { volatile int x = d, y = e; r[i] = (int)((unsigned)(a[i] / x) + i % y); s[i] = a[i] % x; } }
KEEP int sum(int n, int d, const int *a) { int s = 0; for (int i = 0; i < n; i++) s = (int)((unsigned)s + a[i] % d); return s; }
KEEP int sum_0(int n, int d, const int *a) { int s = 0; for (int i = 0; i < n; i++) { volatile int x = d; s = (int)((unsigned)s + a[i] % x); } return s; }
/* Not in every round, so what is divided by may be nothing. */
KEEP void some(int n, int d, int *restrict r, const int *restrict a) { for (int i = 0; i < n; i++) if (a[i] & 1) r[i] = a[i] / d; }
static sigjmp_buf out; static void stopped(int s) { siglongjmp(out, 1); }
#define N 67
static int a[N]; static short h[N]; static unsigned char c[N];
static const int hard[] = { 0, 1, -1, 2, -2, 3, 7, INT_MAX, INT_MIN, INT_MAX - 1, INT_MIN + 1, 46341, 46340, 65535, 65536, -65537, 1 << 30, (1 << 30) - 1, 0x55555555, 1000000007 };
#define H (int)(sizeof hard / sizeof *hard)
int bad;
static volatile int nothing;                  /* 0, which a compiler is not to see divided by */
/* Of every result, to be held against another compiler's. */
static unsigned long all = 1469598103934665603ul;
static void noted(const void *at, unsigned long bytes) { const unsigned char *b = at; while (bytes--) all = (all ^ *b++) * 1099511628211ul; }
#define TRY(name, R, A, by) do { R x[N], y[N]; memset(x, 9, sizeof x); memset(y, 9, sizeof y); name(n, by, x, A); name##_0(n, by, y, A); noted(x, sizeof x); if (memcmp(x, y, sizeof x)) { bad++; printf(#name " n=%d by=%ld\n", n, (long)(by)); } } while (0)
int main(void) {
  unsigned seed = 1;
  for (int turn = 0; turn < 400; turn++) {
    for (int i = 0; i < N; i++) { seed = seed * 1664525u + 1013904223u; a[i] = turn % 3 == 0 ? hard[(i + turn) % H] : turn % 3 == 1 ? (int)seed : (int)(seed >> 12); h[i] = (short)(seed >> 9); c[i] = seed >> 20; }
    int d = turn % 2 ? hard[turn / 2 % H] : (int)(seed >> (turn % 31)); if (d == 0) d = 5;
    int n = turn % (N + 1);
    if (d == -1) for (int i = 0; i < N; i++) if (a[i] == INT_MIN) a[i] = 0;
    /* A multiple of what is divided by, and one less and one more: where a quotient is nearest to the next. */
    if (turn % 4 == 0) for (int i = 0; i < N; i++) { long k = (long)d * (a[i] / d) + i % 3 - 1; if (k > INT_MIN && k <= INT_MAX) a[i] = (int)k; }
    TRY(q, int, a, d); TRY(m, int, a, d); TRY(uq, unsigned, (unsigned *)a, (unsigned)d); TRY(um, unsigned, (unsigned *)a, (unsigned)d);
    TRY(md, double, a, d); TRY(qf, float, a, d); TRY(ql, long, a, d); TRY(ms, short, h, d); TRY(uh, unsigned, (unsigned short *)h, (unsigned)d); TRY(ub, unsigned long, c, (unsigned)d);
    if ((short)d) { TRY(sq, int, h, (short)d); TRY(hm, short, h, (short)d); TRY(hq, unsigned short, (unsigned short *)h, (unsigned short)d); }
    if ((signed char)d) { TRY(bq, signed char, (signed char *)c, (signed char)d); TRY(bm, unsigned char, c, (unsigned char)d); }
    /* The least there is by -1 is no fault where it was widened first. */
    h[n % N] = -32768; c[n % N] = 128; TRY(sq, int, h, (short)-1); TRY(bq, signed char, (signed char *)c, (signed char)-1); TRY(hm, short, h, (short)-1);
    static long w[N]; for (int i = 0; i < N; i++) w[i] = (long)a[i] * (turn % 5 ? a[(i + 7) % N] : 1) + i;
    if (d == -1) for (int i = 0; i < N; i++) if (w[i] == (long)(1ul << 63)) w[i] = 0;
    long e = turn % 3 ? d : (long)d * 1048576; TRY(lq, long, w, e); TRY(lm, long, w, e); TRY(uq8, unsigned long, (unsigned long *)w, (unsigned long)e); TRY(um8, unsigned long, (unsigned long *)w, (unsigned long)e); TRY(li, int, a, e);
    int x[N], y[N], s[N], t[N]; memset(x, 0, sizeof x); memset(y, 0, sizeof y); memset(s, 0, sizeof s); memset(t, 0, sizeof t);
    both(n, d, d == INT_MIN ? 3 : d < 0 ? -d : d, x, s, a); both_0(n, d, d == INT_MIN ? 3 : d < 0 ? -d : d, y, t, a);
    if (memcmp(x, y, sizeof x) || memcmp(s, t, sizeof s)) { bad++; printf("both n=%d d=%d\n", n, d); }
    if (sum(n, d, a) != sum_0(n, d, a)) { bad++; printf("sum n=%d d=%d\n", n, d); }
  }
  /* No round, nothing divided: by nothing or not. */
  { int r[N]; q(0, nothing, r, a); m(-1, nothing, r, a); for (int i = 0; i < N; i++) a[i] = 2 * i; some(N, nothing, r, a); }
#ifdef __x86_64__
  signal(SIGFPE, stopped);
  { int r[N]; volatile int hits = 0; if (sigsetjmp(out, 1)) hits++; else q(N, nothing, r, a); if (sigsetjmp(out, 1)) hits++; else m(8, nothing, r, a);
    for (int i = 0; i < N; i++) a[i] = i; a[N - 1] = INT_MIN; if (sigsetjmp(out, 1)) hits++; else q(N, -1, r, a);
    if (hits != 3) { bad++; printf("stopped %d times\n", hits); } }
#endif
  printf("%d bad, %016lx\n", bad, all); return bad != 0;
}
