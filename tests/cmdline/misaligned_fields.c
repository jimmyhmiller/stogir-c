/* Records whose fields are not where their types are aligned to, and records of vectors, handed to and taken from a file that
 * another compiler made (WHO 1: this file's functions; 2: what calls them; neither: both). On x86-64
 * such a record is in memory however small it is. */
#include <stdarg.h>
#include <stdio.h>
#define PK __attribute__((packed))
typedef int loose __attribute__((aligned(1)));
typedef struct PK { char a; int b; } Int;
typedef struct PK { char a; double b; } Double;
typedef struct PK { int a; char b; } Tail;           /* all in place */
typedef struct PK { char a; int b : 24; } Bits;      /* a bit-field is asked nothing */
typedef struct PK { char a; char b[7]; } Chars;
typedef struct PK { char a; short b[3]; } Shorts;
typedef struct PK { char a; struct { int x; } b; } Inner;
typedef struct PK { char a; struct PK { int x; } b; } Both;
typedef struct { char a; loose b; } Loose;
typedef union PK { char a; int b; } Union;
typedef struct PK { char a; _Complex float b; } Complex;
typedef struct PK { long a; char c; short b; float d; } Late; /* the second word only */
typedef struct PK { char a; int none[0]; } None;
/* In one vector register, whole; in two of different kinds; and in halves. */
typedef float V2 __attribute__((vector_size(8)));
typedef float V4 __attribute__((vector_size(16)));
typedef struct { V4 b; } Vector;
typedef struct { struct { V4 x[1]; } b; } Deep;
typedef struct { V2 b; long c; } Half;
typedef struct { V2 a, b; } Halves;
typedef union { V4 b; float f[4]; } Floats;
typedef union { V4 b; int i; } Mixed;
/* One word and as much again of nothing: one register, but sixteen bytes on the stack. */
typedef struct __attribute__((aligned(16))) { long b; } Padded;
typedef struct __attribute__((aligned(16))) { double b; } PaddedDouble;
typedef struct __attribute__((aligned(16))) { char a; short b; } PaddedSmall;
/* Aligned by a member's own attribute, larger than two words, and not aligned at all. */
typedef struct { __attribute__((aligned(16))) long b; } Member;
typedef struct { __attribute__((aligned(16))) long a; long b; } Members;
/* And records of floats, in registers of their own and then where the stack has a multiple of 16. */
typedef struct { __attribute__((aligned(16))) float a; float b, c, d; } Floats16;
typedef struct { __attribute__((aligned(16))) double a; double b; } Doubles16;
typedef struct __attribute__((aligned(16))) { double a, b; } PaddedDoubles;
typedef struct __attribute__((aligned(16))) { long a, b, c; } Large;
typedef struct PK { long double b; } PackedLong;
typedef struct { long double b; } Long;
#define ALL(X) X(Floats16, d) X(Doubles16, a) X(PaddedDoubles, a) X(Member, b) X(Members, b) X(Large, c) X(PackedLong, b) X(Long, b) X(Padded, b) X(PaddedDouble, b) X(PaddedSmall, b) X(Vector, b[3]) X(Deep, b.x[0][2]) X(Half, b[1]) X(Halves, b[1]) X(Floats, b[3]) X(Mixed, b[3]) X(Int, b) X(Double, b) X(Tail, b) X(Bits, b) X(Chars, b[2]) X(Shorts, b[1]) X(Inner, b.x) \
  X(Both, b.x) X(Loose, b) X(Union, b) X(Late, b) X(None, a)
#define DECLARE(T, f) long take_##T(long x, T r, double d, T s, long y); T give_##T(long x, int v); \
  long late_##T(long i1, long i2, long i3, long i4, long i5, long i6, double d1, double d2, double d3, double d4, \
                double d5, double d6, double d7, double d8, long x, T r, int y, T s, T t, long z); long some_##T(int n, ...); \
  long far_##T(double d1, double d2, double d3, double d4, double d5, double d6, double d7, double d8, double d9, T r, double e, T s);
ALL(DECLARE)
long take_Complex(long x, Complex r, long y);
#if WHO != 2
#define DEFINE(T, f)                                                                         \
  long take_##T(long x, T r, double d, T s, long y) { return x + 3 * (long)r.f + (long)d + 5 * (long)s.f + 7 * y; } \
  T give_##T(long x, int v) { T r = {0}; r.f = v + x; return r; }                             \
  long late_##T(long i1, long i2, long i3, long i4, long i5, long i6, double d1, double d2, double d3, double d4, \
                double d5, double d6, double d7, double d8, long x, T r, int y, T s, T t, long z) {                  \
    return i1 + i6 + (long)d8 + 3 * x + 5 * (long)r.f + 7 * y + 11 * (long)s.f + 13 * (long)t.f + 17 * z; } \
  long far_##T(double d1, double d2, double d3, double d4, double d5, double d6, double d7, double d8, double d9, T r, double e, T s) { \
    return (long)d9 + 3 * (long)r.f + 5 * (long)e + 7 * (long)s.f; }                          \
  long some_##T(int n, ...) {                                                                 \
    va_list ap; long sum = 0; va_start(ap, n);                                                \
    for (int i = 0; i < n; i++) { T r = va_arg(ap, T); sum = sum * 3 + (long)r.f + va_arg(ap, int); \
      if (i == 0) sum += va_arg(ap, int); } /* what follows is at the other eightbyte */ \
    va_end(ap); return sum; }
ALL(DEFINE)
long take_Complex(long x, Complex r, long y) { return x + (long)__real__ r.b * 3 + (long)__imag__ r.b * 5 + y; }
#endif
#if WHO != 1
/* clang for macOS puts an unnamed record of a 16-byte vector where its own va_arg does not look for it. */
#if defined __APPLE__ && defined MIXED
#define VARIADIC(T) (_Alignof(T) <= 8 || sizeof(T) > 16)
#else
#define VARIADIC(T) 1
#endif
/* gcc and clang for AArch64 Linux do not agree where a packed long double is on the stack. */
#if defined __aarch64__ && defined __linux__
#define FAR(T) (sizeof(T) != 16 || _Alignof(T) > 1)
#else
#define FAR(T) 1
#endif
int main(void) {
  int bad = 0;
#define CHECK(T, f) {                                                                         \
    T r = {0}, s = {0}; r.f = 11; s.f = 23;                                                   \
    long got = take_##T(1, r, 2.0, s, 4), want = 1 + 33 + 2 + 115 + 28;                       \
    if (got != want) { printf("take " #T ": %ld, not %ld\n", got, want); bad++; }             \
    T g = give_##T(30, 12); if ((long)g.f != 42) { printf("give " #T ": %ld\n", (long)g.f); bad++; } \
    got = late_##T(1, 0, 0, 0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 3, 4, r, 5, s, r, 6);                \
    want = 1 + 2 + 3 + 12 + 55 + 35 + 253 + 143 + 102;                                        \
    if (got != want) { printf("late " #T ": %ld, not %ld\n", got, want); bad++; }             \
    if (FAR(T)) {                                                                           \
    got = far_##T(0, 0, 0, 0, 0, 0, 0, 0, 2, r, 3, s); want = 2 + 33 + 15 + 161;              \
    if (got != want) { printf("far " #T ": %ld, not %ld\n", got, want); bad++; } }              \
    if (VARIADIC(T)) {                                                                      \
    got = some_##T(9, r, 1, 0, s, 2, r, 3, s, 4, r, 5, s, 6, r, 7, s, 8, r, 9); want = 0;        \
    for (int i = 0; i < 9; i++) want = want * 3 + (i & 1 ? 23 : 11) + i + 1;                  \
    if (got != want) { printf("some " #T ", nine: %ld, not %ld\n", got, want); bad++; }       \
    got = some_##T(3, r, 1, 0, s, 2, r, 3); want = ((11 + 1) * 3 + 23 + 2) * 3 + 11 + 3;         \
    if (got != want) { printf("some " #T ": %ld, not %ld\n", got, want); bad++; } } }
  ALL(CHECK)
  Complex c; __real__ c.b = 6; __imag__ c.b = 8;
  if (take_Complex(1, c, 2) != 61) { puts("take Complex"); bad++; }
  if (!bad) puts("ok");
  return bad != 0;
}
#endif
