// Cross-ABI caller: tests binary compatibility between clang and stogir-cc
#include <stdio.h>
#include <stdint.h>

#if defined(__linux__) && defined(__x86_64__)
#include "aligned.h"

static void check_alignment(int n) {
  struct A32 a = {{10, 20, 30, 40}};
  struct A64 b = {{1, 2, 3, 4, 5, 6, 7, 8}};
  long first = take_aligned(a, b, 12);
#ifdef TEST_DYNAMIC_FRAME
  volatile char pad[n];
#else
  volatile char pad[96];
#endif
  pad[n-1] = 9;
  long second = take_variadic(6, 1, 2, 3, 4, 5, 6, a, b, 123L);
  printf("aligned=%ld,%ld,%d\n", first, second, pad[n-1]);
}
#endif

struct Small { int a; short b; char c; };
struct Pair { long a; long b; };
struct Big { long a; long b; long c; long d; };
struct Hfa2 { float x; float y; };
struct Hfa4 { double a; double b; double c; double d; };
struct Named { int id; };
typedef union { struct Named *named; const char *text; long *count; } AnyArg __attribute__((__transparent_union__));

struct Small make_small(int a, short b, char c);
int sum_small(struct Small s);
struct Pair add_pair(struct Pair p, struct Pair q);
struct Big make_big(long a, long b, long c, long d);
long sum_big(struct Big x);
struct Hfa2 add_hfa2(struct Hfa2 u, struct Hfa2 v);
struct Hfa4 scale_hfa4(struct Hfa4 h, double k);
long take_any(int which, AnyArg a, double scale);
long many_args(int a1, short a2, char a3, int a4, long a5, int a6, long a7, int a8,
               int a9, short a10, char a11, long a12);

int main(void) {
#if defined(__APPLE__) && defined(__aarch64__)
  struct Empty { char bytes[0]; };
  struct Hfa3 { float x, y, z; };
  extern int variadic_records(int, ...);
  if (!variadic_records(10, (struct Hfa2){1, 2}, (struct Empty){}, 20,
                        (struct Hfa3){3, 4, 5}, 30, (struct Hfa4){6, 7, 8, 9}, 40))
    return 1;
#endif
  struct Small s = make_small(100, -20, 5);
  printf("small=%d\n", sum_small(s));

  struct Pair p1 = { 10, 20 }, p2 = { 30, 40 };
  struct Pair pr = add_pair(p1, p2);
  printf("pair=%ld,%ld\n", pr.a, pr.b);

  struct Big b = make_big(1, 2, 3, 4);
  printf("big=%ld\n", sum_big(b));

  struct Hfa2 h2 = add_hfa2((struct Hfa2){ 1.5f, 2.5f }, (struct Hfa2){ 3.0f, 4.0f });
  printf("hfa2=%.1f,%.1f\n", h2.x, h2.y);

  struct Hfa4 h4 = scale_hfa4((struct Hfa4){ 1.0, 2.0, 3.0, 4.0 }, 2.5);
  printf("hfa4=%.1f,%.1f,%.1f,%.1f\n", h4.a, h4.b, h4.c, h4.d);

  long m = many_args(1, -2, 3, -4, 5, -6, 7, -8, 9, -10, 11, -12);
  printf("many=%ld\n", m);
  struct Named nm = { 21 };
  long cnt = 50;
  AnyArg whole = { .count = &cnt };
  printf("any=%ld,%ld,%ld,%ld\n", take_any(0, &nm, 2.0), take_any(1, "A", 1.0), take_any(2, &cnt, 0.5),
         take_any(2, whole, 3.0));
#if defined(__linux__) && defined(__x86_64__)
  extern __float128 mix128(double, __float128, long, __float128);
  __float128 q = mix128(2.0, 1.0Q + 0x1p-112Q, 1, 3.0Q);
  printf("quad=%a\n", (double)q);
  __float128 wide = 1.0Q + 0x1p-112Q;
  quad_int v = {3, 5, 7, 11};
  if (!take_wide(2.5, 5, wide, v, wide, v, wide, v, wide, v, wide, v)) return 1;
  volatile int size = 17;
  for (int i = 0; i < 4; ++i) check_alignment(size + 16 * i);
#endif
  return 0;
}
