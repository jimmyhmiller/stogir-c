// Variadic functions (C11 §7.16): every kind of argument the calling convention
// passes differently, in registers and past them on the stack, va_copy, and a
// va_list handed on to another function.
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

typedef struct { int a, b; } Ints;                 // one integer eightbyte
typedef struct { double x, y; } Dbls;              // two vector eightbytes
typedef struct { long l; double d; } Mixed;        // integer, then vector
typedef struct { double d; long l; } Mixed2;       // vector, then integer
typedef struct { float f, g; int i; } Small;       // vector, integer (12 bytes)
typedef struct { long a, b, c, d; } Big;           // in memory
typedef struct { char c[3]; } Odd;                 // 3 bytes
typedef struct { _Alignas(16) long v; } Aligned;   // aligned to 16, in registers

static long ints(int n, ...) {
  va_list ap;
  va_start(ap, n);
  long s = 0;
  for (int i = 0; i < n; i++) s = s * 3 + va_arg(ap, int);
  va_end(ap);
  return s;
}

static double dbls(int n, ...) {
  va_list ap;
  va_start(ap, n);
  double s = 0;
  for (int i = 0; i < n; i++) s = s * 0.5 + va_arg(ap, double);
  va_end(ap);
  return s;
}

// Named arguments that take registers of both kinds first.
static void named(int a, double b, long c, double d, const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  printf("named %d %g %ld %g:", a, b, c, d);
  for (const char *p = fmt; *p; p++) {
    switch (*p) {
      case 'i': printf(" i%d", va_arg(ap, int)); break;
      case 'l': printf(" l%ld", va_arg(ap, long)); break;
      case 'u': printf(" u%llu", va_arg(ap, unsigned long long)); break;
      case 'd': printf(" d%g", va_arg(ap, double)); break;
      case 'p': printf(" p%s", va_arg(ap, char *)); break;
      case 'I': { Ints v = va_arg(ap, Ints); printf(" I%d,%d", v.a, v.b); break; }
      case 'D': { Dbls v = va_arg(ap, Dbls); printf(" D%g,%g", v.x, v.y); break; }
      case 'M': { Mixed v = va_arg(ap, Mixed); printf(" M%ld,%g", v.l, v.d); break; }
      case 'N': { Mixed2 v = va_arg(ap, Mixed2); printf(" N%g,%ld", v.d, v.l); break; }
      case 'S': { Small v = va_arg(ap, Small); printf(" S%g,%g,%d", v.f, v.g, v.i); break; }
      case 'B': { Big v = va_arg(ap, Big); printf(" B%ld,%ld,%ld,%ld", v.a, v.b, v.c, v.d); break; }
      case 'O': { Odd v = va_arg(ap, Odd); printf(" O%c%c%c", v.c[0], v.c[1], v.c[2]); break; }
      case 'A': { Aligned v = va_arg(ap, Aligned); printf(" A%ld", v.v); break; }
      case 'w': { __int128 v = va_arg(ap, __int128); printf(" w%llx:%llx", (unsigned long long)(v >> 64), (unsigned long long)v); break; }
      case 'L': printf(" L%.20Lg", va_arg(ap, long double)); break;
    }
  }
  printf("\n");
  va_end(ap);
}

// Six integer and eight vector named parameters: every variadic one is on the stack.
static double full(long a, long b, long c, long d, long e, long f, double g, double h, double i,
                   double j, double k, double l, double m, double n, ...) {
  va_list ap;
  va_start(ap, n);
  double s = a + b + c + d + e + f + g + h + i + j + k + l + m + n;
  s += va_arg(ap, int);
  s += va_arg(ap, double);
  Dbls v = va_arg(ap, Dbls);
  s += v.x * v.y;
  s += va_arg(ap, long);
  va_end(ap);
  return s;
}

static int format_to(char *out, size_t size, const char *fmt, va_list ap) {
  return vsnprintf(out, size, fmt, ap);
}

static int formatted(char *out, size_t size, const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  int n = format_to(out, size, fmt, ap);
  va_end(ap);
  return n;
}

// Reading the same arguments twice, through a copy, and a va_list passed by address.
static long take_one(va_list *ap) { return va_arg(*ap, long); }

static long twice(int n, ...) {
  va_list ap, again;
  va_start(ap, n);
  va_copy(again, ap);
  long s = 0;
  for (int i = 0; i < n; i++) s += take_one(&ap);
  for (int i = 0; i < n; i++) s += 10 * va_arg(again, long);
  va_end(again);
  va_end(ap);
  return s;
}

int main(void) {
  printf("ints %ld\n", ints(9, 1, 2, 3, 4, 5, 6, 7, 8, 9));
  printf("dbls %g\n", dbls(11, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0, 10.0, 11.0));
  Ints ii = { 3, 4 };
  Dbls dd = { 1.5, 2.5 };
  Mixed mm = { 9, 0.75 };
  Mixed2 nn = { 0.125, -9 };
  Small ss = { 1.25f, 2.5f, 77 };
  Big bb = { 1, 2, 3, 4 };
  Odd oo = { { 'x', 'y', 'z' } };
  Aligned aa = { 99 };
  __int128 ww = ((__int128)0x1234 << 64) | 0x5678;
  long double ld = 1.0L / 3.0L;
  named(1, 2.5, 3, 4.5, "ildpu", 10, 20L, 0.5, "str", 18446744073709551615ULL);
  named(1, 2.5, 3, 4.5, "IDMNSBOA", ii, dd, mm, nn, ss, bb, oo, aa);
  named(1, 2.5, 3, 4.5, "dddddddLdIdDw", 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, ld, 8.0, ii, 9.0, dd, ww);
  named(1, 2.5, 3, 4.5, "iiiiDiMiNiwL", 1, 2, 3, 4, dd, 5, mm, 6, nn, 7, ww, ld);
  printf("full %g\n", full(1, 2, 3, 4, 5, 6, 0.5, 0.5, 0.5, 0.5, 0.5, 0.5, 0.5, 0.5, 100, 0.25, dd, 1000L));
  char text[100];
  int n = formatted(text, sizeof text, "%d-%s-%.2f-%c-%ld", 42, "abc", 3.14159, 'q', 123456789012L);
  printf("formatted %d %s\n", n, text);
  printf("twice %ld\n", twice(4, 1L, 2L, 3L, 4L));
  return 0;
}
