// Calls of the C library that are an instruction or a few: each must be what
// the library's own gives, for signed zeros, infinities and what is no number too.
#include <complex.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static void show(double x) {
  if (x != x) printf(" nan"); else printf(" %a", x);
}

__attribute__((noinline)) void rounds(double x, float y) {
  show(floor(x)); show(ceil(x)); show(trunc(x)); show(round(x));
  show(floorf(y)); show(ceilf(y)); show(truncf(y)); show(roundf(y));
  printf("\n");
}

__attribute__((noinline)) int down(double x) { return (int)floor(x) & 255; }
__attribute__((noinline)) int up(float x) { return (int)ceilf(x); }
__attribute__((noinline)) long down_long(double x) { return (long)floor(x); }
__attribute__((noinline)) long near_long(double x) { return (long)round(x); }
__attribute__((noinline)) unsigned down_unsigned(double x) { return (unsigned)floor(x); }
__attribute__((noinline)) long down_float(float x) { return (long)floorf(x); }

__attribute__((noinline)) void extremes(double x, double y) {
  // Of two zeros either may come out.
  if (x == 0 && y == 0) return;
  show(fmin(x, y)); show(fmax(x, y)); show(fminf(x, y)); show(fmaxf(x, y));
  printf("\n");
}

__attribute__((noinline)) double complex times(double complex a, double complex b) { return a * b; }
__attribute__((noinline)) float complex timesf(float complex a, float complex b) { return a * b; }
__attribute__((noinline)) double size(double complex z) { return creal(z) * creal(z) + cimag(z) * cimag(z); }
__attribute__((noinline)) float sizef(float complex z) { return crealf(z) + cimagf(z); }

__attribute__((noinline)) int escape(double complex c) {
  double complex z = c;
  int i = 1;
  while (size(z) <= 4.0 && i++ < 1000) z = z * z + c;
  return i;
}

struct Name { int before; char text[16]; int after; };
static const char greeting[] = "hello there";
__attribute__((noinline)) char *name(struct Name *n, int which) {
  if (which == 0) return strcpy(n->text, "a name");
  if (which == 1) return strcpy(n->text, "");
  if (which == 2) return strcpy(n->text, greeting);
  if (which == 3) return strcpy(n->text, "fifteen letters");
  return strcpy(n->text + 2, "cut\0off") + 1;
}

// A function of the same name that is the program's own is what is called.
static double fmaxl_own(double x) { return x + 1; }

static double complex pair(double re, double im) {
  double complex z;
  ((double *)&z)[0] = re;
  ((double *)&z)[1] = im;
  return z;
}

int main(void) {
  double inf = INFINITY, nan = NAN;
  double xs[] = {0.0, -0.0, 0.4, 0.5, -0.5, 1.5, 2.5, -2.5, -0.1, 1e300, -1e300, 4503599627370497.5, 0.49999999999999994, 255.99, -1.01, inf, -inf, nan};
  int n = sizeof xs / sizeof *xs;
  for (int i = 0; i < n; i++) rounds(xs[i], (float)xs[i]);
  for (int i = 0; i < n; i++)
    if (xs[i] > -1e6 && xs[i] < 1e6)
      printf("%d %d %ld %ld %ld\n", down(xs[i]), up(xs[i]), down_long(xs[i]), near_long(xs[i]), down_float(xs[i]));
  printf("%u %u\n", down_unsigned(3e9 + 0.5), down_unsigned(7.9));
  for (int i = 0; i < n; i++)
    for (int j = 0; j < n; j++) extremes(xs[i], xs[j]);
  double parts[] = {0.0, -0.0, 1.5, -2.25, 0x1p400, inf, -inf, nan};
  for (int i = 0; i < 8 * 8 * 8 * 8; i++) {
    double complex a = pair(parts[i & 7], parts[i >> 3 & 7]), b = pair(parts[i >> 6 & 7], parts[i >> 9 & 7]);
    double complex z = times(a, b);
    float complex f = timesf(a, b);
    show(creal(z)); show(cimag(z)); show(crealf(f)); show(cimagf(f)); show(size(a)); show(sizef(a));
    if (i % 4 == 3) printf("\n");
  }
  printf("%d %d %d\n", escape(0.1 + 0.2 * I), escape(1 + I), escape(-0.75 + 0.1 * I));
  for (int i = 0; i < 5; i++) {
    struct Name v = {7, "################", 9};
    char *p = name(&v, i);
    printf("%d %d %d ", v.before, v.after, (int)(p - v.text));
    for (int k = 0; k < 16; k++) printf("%02x", (unsigned char)v.text[k]);
    printf("\n");
  }
  printf("%g\n", fmaxl_own(2));
  return 0;
}
