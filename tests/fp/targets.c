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

/* Of several attributes, each says something; about one thing, the last. */
__attribute__((target("fma"))) __attribute__((target("avx2"))) F both_one BODY
__attribute__((target("avx2"))) __attribute__((target("fma"))) F both_turned_one BODY
__attribute__((target("no-fma"))) __attribute__((target("fma"))) F off_on_one BODY
__attribute__((target("fma"))) __attribute__((target("no-fma"))) F on_off_two BODY
/* A later declaration that says anything says all of it. */
T("no-fma") replaced_one(double, double, double);
T("fma") replaced_one BODY
/* A processor is all that is said: nothing before it counts. */
T("fma,arch=x86-64") only_processor_two BODY
T("arch=x86-64") plain_processor_two BODY
T("arch=x86-64,fma") processor_and_one BODY
T("no-fma,arch=haswell") better_processor_one BODY
T("fma") kept_one(double, double, double);
F kept_one(double, double, double);
F kept_one BODY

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

/* A pragma over the declaration alone is of the body too, and an attribute comes after it. */
#pragma GCC push_options
#pragma GCC target("no-fma")
F over_declaration_two(double, double, double);
F over_other_one(double, double, double);
T("fma") pragma_attribute_one BODY
#pragma GCC target("fma")
F over_asked_one(double, double, double);
T("no-fma") pragma_refused_two BODY
#pragma GCC target("arch=x86-64")
F pragma_processor_two BODY
#pragma GCC pop_options
F over_declaration_two BODY
T("fma") over_other_one BODY
F over_asked_one BODY

/* What was never put by cannot be taken back. */
#pragma GCC target("fma")
#pragma GCC pop_options
F not_taken_back_one BODY
#pragma GCC reset_options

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

/* The library's fma is that instruction where there is one, and a call elsewhere. */
T("fma") asks_for_it(double a, double b, double c) { return __builtin_fma(a, b, c); }
__attribute__((noinline, target("fma"))) float asks_for_float(float a, float b, float c) { return __builtin_fmaf(a, b, c); }
T("no-fma") asks_in_vain(double a, double b, double c) { return __builtin_fma(a, b, c); }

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
  ONE(both_one) ONE(both_turned_one) ONE(off_on_one) ONE(replaced_one) ONE(kept_one)
  ONE(over_other_one) ONE(pragma_attribute_one) ONE(over_asked_one)
  ONE(processor_and_one) ONE(better_processor_one) ONE(not_taken_back_one)
  TWO(only_processor_two) TWO(plain_processor_two) TWO(pragma_processor_two)
  TWO(on_off_two) TWO(over_declaration_two) TWO(pragma_refused_two)
  TWO(attribute_two) TWO(without_avx_two) TWO(processor_two) TWO(declared_two) TWO(pragma_two) TWO(outer_two)
  TWO(operator_two) TWO(clang_two) TWO(clang_inside_two) TWO(constant_two)
  if (merged_none(u, u, c) != 0x1p-56) bad = 1;
  if (asks_for_it(u, u, c) != 0x1p-56 || asks_in_vain(u, u, c) != 0x1p-56) bad = 1;
  if (asks_for_float(0x1.002p0f, 0x1.002p0f, -0x1.004p0f) != 0x1p-22f) bad = 1;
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
