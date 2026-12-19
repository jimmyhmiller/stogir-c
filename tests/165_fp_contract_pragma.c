// #pragma STDC FP_CONTRACT: where it is OFF, a product is rounded before it is added.
#include <stdio.h>

// 1 - (1+e)(1-e) is 0 if the product is rounded first, and e*e if not.
#define E 0x1p-30

#pragma STDC FP_CONTRACT OFF
double whole_file(double a, double b, double c) { return c - a * b; }
#pragma STDC FP_CONTRACT DEFAULT

double in_body(double a, double b, double c) {
#pragma STDC FP_CONTRACT OFF
  return c - a * b;
}

double in_block(double a, double b, double c) {
  double r = 0;
  if (c != 0) {
    _Pragma("STDC FP_CONTRACT OFF")
    r = c - a * b;
  }
  return r;
}

static inline double put_in_place(double a, double b, double c) {
#pragma STDC FP_CONTRACT OFF
  return c - a * b;
}
double caller(double a, double b, double c) { return put_in_place(a, b, c); }

__attribute__((always_inline)) static inline double forced(double a, double b, double c) {
#pragma STDC FP_CONTRACT OFF
  return c - a * b;
}
double forced_caller(double a, double b, double c) { return forced(a, b, c); }

double in_expression(double a, double b, double c) {
  return ({
#pragma STDC FP_CONTRACT OFF
    c - a * b;
  });
}

void in_loop(double *restrict r, const double *a, const double *b, int n) {
#pragma STDC FP_CONTRACT OFF
  for (int i = 0; i < n; i++) r[i] = 1 - a[i] * b[i];
}

int main(void) {
  volatile double e = E;
  double a = 1 + e, b = 1 - e, c = 1 + 0 * e;
  printf("%g %g %g\n", whole_file(a, b, c), in_body(a, b, c), in_block(a, b, c));
  printf("%g %g %g\n", caller(a, b, c), forced_caller(a, b, c), in_expression(a, b, c));
  double x[19], y[19], r[19], sum = 0;
  for (int i = 0; i < 19; i++) x[i] = a, y[i] = b;
  in_loop(r, x, y, 19);
  for (int i = 0; i < 19; i++) sum += r[i];
  printf("%g\n", sum);
  return 0;
}
