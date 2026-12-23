/* Which functions may be made of FMA's instructions, as they say themselves (tools/test.py).
   A name ends in what is right under -mfma: _one a fused product and sum, _two two operations. */
double fabs(double);
#ifdef RUN
#include <stdio.h>
#endif
#define F __attribute__((noinline)) double
#define T(...) __attribute__((noinline, target(__VA_ARGS__))) double
#define BODY (double a, double b, double c) { return a * b + c; }

F plain_one BODY
T("no-fma") attribute_two BODY
T("no-avx") without_avx_two BODY
T("arch=x86-64,tune=generic", "no-fma") processor_two BODY
T("avx2,fma") asked_one BODY
T("arch=haswell") haswell_one BODY
T("no-fma,fma") last_one BODY
T("no-popcnt") population_one(double a, double b, double c) { return a * b + c + __builtin_popcountll((unsigned long long)c) * 0; }
__attribute__((target("no-fma"))) double declared_two(double, double, double);
F declared_two BODY

#pragma GCC push_options
#pragma GCC target("no-fma")
F pragma_two BODY
#pragma GCC push_options
#pragma GCC target ("fma")
F inner_one BODY
#pragma GCC pop_options
F outer_two BODY
#pragma GCC reset_options
F reset_one BODY
#pragma GCC pop_options
F after_one BODY
_Pragma("GCC push_options") _Pragma("GCC target(\"no-fma\")")
F operator_two BODY
_Pragma("GCC pop_options")

#pragma clang fp contract(off)
F clang_two BODY
#pragma clang fp reassociate(off) contract(on)
F clang_one BODY
F clang_inside_two(double a, double b, double c) {
#pragma clang fp contract(off)
  return a * b + c;
}
F clang_after_one BODY

/* One made of a fused instruction is not merged into one that may have none. */
static inline __attribute__((target("fma"))) double small_one(double a, double b, double c) { return a * b + c; }
T("no-fma") merged_none(double a, double b, double c) { return small_one(a, b, c); }

/* A product of constants is rounded first, at every level. */
#define U 0x1.0000001p0
F constant_two(double a, double b, double c) { return fabs(U) * U + c; }

__attribute__((noinline, target("no-fma"))) void row(double *restrict x, const double *y, const double *z, int n) {
  for (int i = 0; i < n; i++) x[i] = x[i] * y[i] + z[i];
}
#ifdef RUN
int main(void) {
  double u = U, c = -0x1.0000002p0, x[9], y[9], z[9];
  int bad = 0;
#define ONE(f) if (f(u, u, c) != 0x1p-56) { printf("%s %a\n", #f, f(u, u, c)); bad = 1; }
#define TWO(f) if (f(u, u, c) != 0) { printf("%s %a\n", #f, f(u, u, c)); bad = 1; }
  ONE(asked_one) ONE(haswell_one) ONE(last_one) ONE(inner_one)
  TWO(attribute_two) TWO(without_avx_two) TWO(processor_two) TWO(declared_two) TWO(pragma_two) TWO(outer_two)
  TWO(operator_two) TWO(clang_two) TWO(clang_inside_two) TWO(constant_two)
  if (merged_none(u, u, c) != 0x1p-56) bad = 1;
#ifdef FUSED
  ONE(plain_one) ONE(population_one) ONE(reset_one) ONE(after_one) ONE(clang_one) ONE(clang_after_one)
#else
  TWO(plain_one) TWO(population_one) TWO(reset_one) TWO(after_one) TWO(clang_one) TWO(clang_after_one)
#endif
  for (int i = 0; i < 9; i++) { x[i] = y[i] = u; z[i] = c; }
  row(x, y, z, 9);
  for (int i = 0; i < 9; i++) if (x[i] != 0) bad = 1;
  return bad;
}
#endif
