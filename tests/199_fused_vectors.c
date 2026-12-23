/* A product and a sum of vectors in one expression are the same at every level, and lane by lane
   what C allows: each lane is rounded once or twice, and on AArch64 once. */
#include <stdio.h>
typedef float F __attribute__((vector_size(16)));
typedef double D __attribute__((vector_size(16)));
#define N __attribute__((noinline))
N F add_f(F a, F b, F c) { return a * b + c; }
N F other_f(F a, F b, F c) { return c + a * b; }
N F sub_f(F a, F b, F c) { return c - a * b; }
N D add_d(D a, D b, D c) { return a * b + c; }
N D sub_d(D a, D b, D c) { return c - a * b; }
N D sum_d(D a, D b, D c) { c += a * b; return c; }
N D splat_d(D a, double b, D c) { return a * b + c; }
N D apart_d(D a, D b, D c) { D p = a * b; return p + c; }
#pragma STDC FP_CONTRACT OFF
N D off_d(D a, D b, D c) { return a * b + c; }
#pragma STDC FP_CONTRACT DEFAULT
int main(void) {
  double u = 0x1.0000001p0, v = 0x1.0000002p0, once = 0x1p-56;
  float uf = 0x1.001p0f, vf = 0x1.002p0f, oncef = 0x1p-24f;
#ifndef __aarch64__
  once = 0; oncef = 0;
#endif
  D a = { u, 3 }, c = { -v, 1 }, d[7] = { add_d(a, a, c), sum_d(a, a, c), splat_d(a, u, c), apart_d(a, a, c), off_d(a, a, c), -sub_d(a, a, -c), sub_d(a, a, c) };
  double want[7][2] = { { once, 10 }, { once, 10 }, { once, 3 * u + 1 }, { 0, 10 }, { 0, 10 }, { once, 10 }, { -v - u * u, -8 } };
  F f = { uf, 3, uf, -2 }, g = { -vf, 1, -vf, 5 }, h[3] = { add_f(f, f, g), other_f(f, f, g), -sub_f(f, f, -g) };
  for (int i = 0; i < 6; i++) for (int j = 0; j < 2; j++)
    if (d[i][j] != want[i][j]) { printf("double %d %d: %a, not %a\n", i, j, d[i][j], want[i][j]); return 1; }
  if (d[6][1] != -8) return 2;
  for (int i = 0; i < 3; i++)
    if (h[i][0] != oncef || h[i][1] != 10 || h[i][2] != oncef || h[i][3] != 9) { printf("float %d: %a %a\n", i, h[i][0], h[i][1]); return 3; }
  puts("ok");
  return 0;
}
