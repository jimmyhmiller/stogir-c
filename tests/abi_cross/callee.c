// Cross-ABI callee: compiled with stogir-cc and called from clang (and vice versa!)
#include <stdint.h>

struct Small { int a; short b; char c; };         // 8B (Word)
struct Pair { long a; long b; };                  // 16B (Pair)
struct Big { long a; long b; long c; long d; };   // 32B (Indirect / sret)
struct Hfa2 { float x; float y; };                // HFA 2x float
struct Hfa4 { double a; double b; double c; double d; }; // HFA 4x double
struct Named { int id; };
// GNU transparent union, as glibc's __SOCKADDR_ARG: passed as its first member.
typedef union { struct Named *named; const char *text; long *count; } AnyArg __attribute__((__transparent_union__));

struct Small make_small(int a, short b, char c) {
  struct Small s = { a, b, c };
  return s;
}

int sum_small(struct Small s) {
  return s.a + s.b + s.c;
}

struct Pair add_pair(struct Pair p, struct Pair q) {
  struct Pair r = { p.a + q.a, p.b + q.b };
  return r;
}

struct Big make_big(long a, long b, long c, long d) {
  struct Big r = { a, b, c, d };
  return r;
}

long sum_big(struct Big x) {
  return x.a * 1 + x.b * 2 + x.c * 3 + x.d * 4;
}

struct Hfa2 add_hfa2(struct Hfa2 u, struct Hfa2 v) {
  struct Hfa2 r = { u.x + v.x, u.y + v.y };
  return r;
}

struct Hfa4 scale_hfa4(struct Hfa4 h, double k) {
  struct Hfa4 r = { h.a * k, h.b * k, h.c * k, h.d * k };
  return r;
}

long many_args(int a1, short a2, char a3, int a4, long a5, int a6, long a7, int a8,
               int a9, short a10, char a11, long a12) {
  return (long)a1 + a2 + a3 + a4 + a5 + a6 + a7 + a8 + a9 + a10 + a11 + a12;
}

long take_any(int which, AnyArg a, double scale) {
  if (which == 0) return (long)(a.named->id * scale);
  if (which == 1) return (long)(a.text[0] * scale);
  return (long)(*a.count * scale);
}

#if defined(__linux__) && defined(__x86_64__)
#include "aligned.h"
#include <stdarg.h>

long take_aligned(struct A32 a, struct A64 b, long end) {
  volatile uintptr_t addr = (uintptr_t)&a | ((uintptr_t)&b >> 1);
  return (addr & 31) ? -1 : a.data[3] + b.data[7] + end;
}

long take_variadic(int count, ...) {
  va_list args;
  va_start(args, count);
  long sum = 0;
  while (count--) sum += va_arg(args, int);
  struct A32 a = va_arg(args, struct A32);
  struct A64 b = va_arg(args, struct A64);
  sum += va_arg(args, long);
  va_end(args);
  return sum + a.data[1] + b.data[2] + b.data[7];
}

// Start one slot into the XMM bank and continue onto the stack.
int take_wide(double start, int count, ...) {
  va_list args;
  va_start(args, count);
  int ok = start == 2.5;
  for (int i = 0; i < count; ++i) {
    __float128 q = va_arg(args, __float128);
    quad_int v = va_arg(args, quad_int);
    if (q != 1.0Q + 0x1p-112Q || v[0] != 3 || v[1] != 5 ||
        v[2] != 7 || v[3] != 11) ok = 0;
  }
  va_end(args);
  return ok;
}

__float128 mix128(double x, __float128 y, long z, __float128 w)
{
    return x * y - w + z;
}
#endif

#if defined(__APPLE__) && defined(__aarch64__)
#include <stdarg.h>

struct Empty { char bytes[0]; };
struct Hfa3 { float x, y, z; };

int variadic_records(int start, ...) {
  va_list ap;
  va_start(ap, start);
  struct Hfa2 pair = va_arg(ap, struct Hfa2);
  struct Empty empty = va_arg(ap, struct Empty);
  int a = va_arg(ap, int);
  struct Hfa3 triple = va_arg(ap, struct Hfa3);
  int b = va_arg(ap, int);
  struct Hfa4 quad = va_arg(ap, struct Hfa4);
  int end = va_arg(ap, int);
  va_end(ap);
  return start == 10 && pair.x == 1 && pair.y == 2 && a == 20
      && triple.x == 3 && triple.y == 4 && triple.z == 5 && b == 30
      && quad.a == 6 && quad.b == 7 && quad.c == 8 && quad.d == 9 && end == 40;
}
#endif
