// long double: the x87's 80-bit extended format on x86-64 (SysV AMD64 §3.1.2),
// double on AArch64 macOS. Every result is printed exactly (%La), so the output
// is what the reference compiler's is on the same target.
#include <float.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

typedef struct { long double v; } Boxed;
typedef struct { int tag; long double v; char c; } Tagged;

static const long double third = 1.0L / 3.0L;
static long double table[] = { 0.1L, -2.5L, 1e300L, 1e-300L, 0.0L, -0.0L };
static long double big = 18446744073709551615.0L;
static long double huge_l = 1.18973149535723176502e+4932L;
static long double tiny_l = 3.64519953188247460253e-4951L;
static long double from_int = (long double)9007199254740993LL;
static long double from_dbl = (long double)0.1;
static long double sum_const = 0.1L + 0.2L - 0.3L;
static int folded_int = (int)(2.5L * 3.0L);
static unsigned long long folded_u64 = (unsigned long long)1e19L;
static long long folded_neg = (long long)-7.9L;
static double folded_dbl = (double)(1.0L / 3.0L);
static float folded_flt = (float)(1.0L / 3.0L);
static _Bool folded_bool = 0.25L;
static int folded_cmp = (0.1L + 0.2L == 0.3L) + 2 * (1.0L / 3.0L < 0.3333333333333333333334L);
static Tagged tagged = { 7, 2.75L, 'x' };

static void show(const char *what, long double x) { printf("%-12s %La\n", what, x); }

static long double add3(long double a, long double b, long double c) { return a + b + c; }

// Arguments past the registers, and long doubles between them.
static long double mix(int a, long double b, double c, int d, long double e, int f, int g,
                       int h, int i, long double j, double k, float l) {
  return a + b * c - d + e * f + g - h + i * j + k + l;
}

static Boxed boxed(long double v) { Boxed b = { v * 2 }; return b; }
static Tagged tagged_of(long double v) { Tagged t = { 1, v, 'q' }; return t; }
static long double unbox(Boxed b) { return b.v + 1; }
static long double untag(Tagged t) { return t.v * t.tag; }

static long double sum_ld(int n, ...) {
  va_list ap;
  va_start(ap, n);
  long double s = 0;
  for (int i = 0; i < n; i++) {
    if (i % 3 == 0) s += va_arg(ap, long double);
    else if (i % 3 == 1) s += va_arg(ap, int);
    else s += va_arg(ap, double);
  }
  va_end(ap);
  return s;
}

static long double (*pick(int k))(long double, long double, long double) { return k ? add3 : 0; }

int main(void) {
  printf("sizeof %d align %d mant %d dig %d\n", (int)sizeof(long double), (int)_Alignof(long double),
         LDBL_MANT_DIG, LDBL_DIG);
  printf("Boxed %d Tagged %d\n", (int)sizeof(Boxed), (int)sizeof(Tagged));

  show("third", third);
  for (int i = 0; i < 6; i++) show("table", table[i]);
  show("big", big);
  show("max", huge_l);
  show("LDBL_MAX", LDBL_MAX);
  show("tiny", tiny_l);
  show("LDBL_MIN", LDBL_MIN);
  show("EPSILON", LDBL_EPSILON);
  show("from_int", from_int);
  show("from_dbl", from_dbl);
  show("sum_const", sum_const);
  printf("folded %d %llu %lld %a %a %d %d\n", folded_int, folded_u64, folded_neg, folded_dbl,
         (double)folded_flt, folded_bool, folded_cmp);
  show("tagged", tagged.v);
  printf("tagged %d %c\n", tagged.tag, tagged.c);

  // Run-time arithmetic, from values the compiler cannot see through.
  volatile long double one = 1, three = 3, ten = 10;
  long double x = one / three;
  show("1/3", x);
  volatile long double x3 = x * three;  // no contraction into a fused multiply-add
  show("x*3-1", x3 - one);
  show("-x", -x);
  show("+x", +x);
  long double acc = 0;
  for (int k = 1; k <= 1000; k++) acc += one / ((long double)k * k);
  show("basel", acc);
  long double p = 1;
  for (int k = 0; k < 40; k++) p *= ten;
  show("1e40", p);
  show("1e40/7", p / 7);
  long double q = x;
  q++;
  ++q;
  q--;
  q *= 4;
  q /= three;
  q -= 0.5L;
  q += 2;
  show("q", q);
  long double post = q++;
  show("post", post);
  show("q after", q);

  // Conversions.
  volatile unsigned long long umax = 18446744073709551615ULL, u63 = 9223372036854775809ULL;
  volatile long long smin = -9223372036854775807LL - 1;
  long double lu = umax, lu63 = u63, ls = smin;
  show("umax", lu);
  show("u63", lu63);
  show("smin", ls);
  printf("back %llu %llu %lld\n", (unsigned long long)lu, (unsigned long long)lu63, (long long)ls);
  volatile long double frac = -7.75L, pos = 1e19L;
  printf("to int %d %ld %u %llu %d %d\n", (int)frac, (long)frac, (unsigned)(-frac), (unsigned long long)pos,
         (short)frac, (signed char)frac);
  printf("to float %a %a\n", (double)x, (double)(float)x);
  volatile float f = 0.1f;
  volatile double d = 0.1;
  show("from float", f);
  show("from double", d);
  printf("bool %d %d %d\n", (_Bool)frac, (_Bool)(frac - frac), !frac);
  __int128 wide = ((__int128)1 << 100) + 12345;
  long double lw = wide;
  show("from i128", lw);
  printf("to i128 %llx %llx\n", (unsigned long long)((__int128)lw >> 64), (unsigned long long)(__int128)lw);
  unsigned __int128 uwide = ~(unsigned __int128)0;
  show("from u128", (long double)uwide);

  // Comparisons, with a NaN.
  volatile long double zero = 0;
  long double nan = zero / zero, inf = one / zero;
  printf("cmp %d %d %d %d %d %d\n", x < one, x <= x, x > one, x >= three, x == x, x != x);
  printf("nan %d %d %d %d %d %d %d\n", nan < one, nan <= one, nan > one, nan >= one, nan == nan,
         nan != nan, nan ? 1 : 0);
  printf("inf %d %d\n", inf > LDBL_MAX, -inf < -LDBL_MAX);
  printf("ternary %d\n", (x > 0 ? x : -x) == x);

  // Calls: arguments in memory, results in st(0).
  show("add3", add3(x, one, three));
  show("mix", mix(1, x, 0.5, 2, three, 3, 4, 5, 6, ten, 0.25, 0.125f));
  show("boxed", boxed(x).v);
  show("unbox", unbox(boxed(three)));
  Tagged t = tagged_of(x);
  show("tagged_of", t.v);
  printf("tagged_of %d %c\n", t.tag, t.c);
  show("untag", untag(t));
  show("varargs", sum_ld(7, x, 2, 0.5, three, 4, 0.25, ten));
  show("pointer", pick(1)(x, x, x));
  add3(one, one, one);  // a result no one reads
  show("after", add3(x, x, one));

  // Arrays, members, and copies through memory.
  long double arr[4] = { x, one, three };
  arr[3] = arr[0] + arr[1];
  Tagged copy = t;
  copy.v += arr[3];
  show("arr", arr[3]);
  show("copy", copy.v);
  long double buf[2];
  memcpy(buf, arr, sizeof buf);
  show("memcpy", buf[1] - buf[0]);
  printf("%.21Lg %.3Lf %Le\n", x, three, p);
  char text[64];
  snprintf(text, sizeof text, "%.18Lg", x);
  printf("text %s\n", text);
  show("fabsl", __builtin_fabsl(-x));
  show("sqrtl", __builtin_sqrtl(three));
  show("infl", __builtin_infl());
  show("huge", __builtin_huge_vall());
  long double stmt = ({ long double s = x; s * 2; });
  show("stmt", stmt);
  return 0;
}
