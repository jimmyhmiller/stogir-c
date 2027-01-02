/* Arithmetic and comparisons of GNU vectors against the same of their lanes, one by one. */
#include <stdio.h>
#include <string.h>
static _Alignas(32) unsigned char a[32], b[32], x[32], y[32];
static unsigned long s = 88172645463325252ul;
static long bad;
static void same(const char *what, int n) { if (memcmp(x, y, n)) { if (bad++ < 9) printf("WRONG %s\n", what); } }
#define OP(V, T, op) { *(V *)x = *(V *)a op *(V *)b; for (unsigned i = 0; i < sizeof(V) / sizeof(T); i++) { volatile T p = ((T *)a)[i], q = ((T *)b)[i]; ((T *)y)[i] = (T)(p op q); } same(#V #op, sizeof(V)); }
#define IS(V, M, T, I, op) { *(M *)x = (M)(*(V *)a op *(V *)b); for (unsigned i = 0; i < sizeof(V) / sizeof(T); i++) { volatile T p = ((T *)a)[i], q = ((T *)b)[i]; ((I *)y)[i] = p op q ? -1 : 0; } same(#V #op, sizeof(V)); }
#define ONE(V, T) { T k = ((T *)b)[1]; *(V *)x = *(V *)a + k; for (unsigned i = 0; i < sizeof(V) / sizeof(T); i++) { volatile T p = ((T *)a)[i], q = k; ((T *)y)[i] = (T)(p + q); } same(#V " and one", sizeof(V)); }
#define ALL(V, M, T, I) OP(V, T, +) OP(V, T, -) OP(V, T, *) ONE(V, T) IS(V, M, T, I, ==) IS(V, M, T, I, !=) IS(V, M, T, I, <) IS(V, M, T, I, >) IS(V, M, T, I, <=) IS(V, M, T, I, >=)
#define BITS(V, T) OP(V, T, &) OP(V, T, |) OP(V, T, ^)
typedef signed char sc8 __attribute__((vector_size(8))); typedef signed char msc8 __attribute__((vector_size(8)));
typedef signed char sc16 __attribute__((vector_size(16))); typedef signed char msc16 __attribute__((vector_size(16)));
typedef signed char sc32 __attribute__((vector_size(32))); typedef signed char msc32 __attribute__((vector_size(32)));
typedef unsigned char uc8 __attribute__((vector_size(8))); typedef signed char muc8 __attribute__((vector_size(8)));
typedef unsigned char uc16 __attribute__((vector_size(16))); typedef signed char muc16 __attribute__((vector_size(16)));
typedef unsigned char uc32 __attribute__((vector_size(32))); typedef signed char muc32 __attribute__((vector_size(32)));
typedef short ss8 __attribute__((vector_size(8))); typedef short mss8 __attribute__((vector_size(8)));
typedef short ss16 __attribute__((vector_size(16))); typedef short mss16 __attribute__((vector_size(16)));
typedef short ss32 __attribute__((vector_size(32))); typedef short mss32 __attribute__((vector_size(32)));
typedef unsigned short us8 __attribute__((vector_size(8))); typedef short mus8 __attribute__((vector_size(8)));
typedef unsigned short us16 __attribute__((vector_size(16))); typedef short mus16 __attribute__((vector_size(16)));
typedef unsigned short us32 __attribute__((vector_size(32))); typedef short mus32 __attribute__((vector_size(32)));
typedef int si8 __attribute__((vector_size(8))); typedef int msi8 __attribute__((vector_size(8)));
typedef int si16 __attribute__((vector_size(16))); typedef int msi16 __attribute__((vector_size(16)));
typedef int si32 __attribute__((vector_size(32))); typedef int msi32 __attribute__((vector_size(32)));
typedef unsigned ui8 __attribute__((vector_size(8))); typedef int mui8 __attribute__((vector_size(8)));
typedef unsigned ui16 __attribute__((vector_size(16))); typedef int mui16 __attribute__((vector_size(16)));
typedef unsigned ui32 __attribute__((vector_size(32))); typedef int mui32 __attribute__((vector_size(32)));
typedef long sl8 __attribute__((vector_size(8))); typedef long msl8 __attribute__((vector_size(8)));
typedef long sl16 __attribute__((vector_size(16))); typedef long msl16 __attribute__((vector_size(16)));
typedef long sl32 __attribute__((vector_size(32))); typedef long msl32 __attribute__((vector_size(32)));
typedef unsigned long ul8 __attribute__((vector_size(8))); typedef long mul8 __attribute__((vector_size(8)));
typedef unsigned long ul16 __attribute__((vector_size(16))); typedef long mul16 __attribute__((vector_size(16)));
typedef unsigned long ul32 __attribute__((vector_size(32))); typedef long mul32 __attribute__((vector_size(32)));
typedef float f8 __attribute__((vector_size(8))); typedef int mf8 __attribute__((vector_size(8)));
typedef float f16 __attribute__((vector_size(16))); typedef int mf16 __attribute__((vector_size(16)));
typedef float f32 __attribute__((vector_size(32))); typedef int mf32 __attribute__((vector_size(32)));
typedef double d8 __attribute__((vector_size(8))); typedef long md8 __attribute__((vector_size(8)));
typedef double d16 __attribute__((vector_size(16))); typedef long md16 __attribute__((vector_size(16)));
typedef double d32 __attribute__((vector_size(32))); typedef long md32 __attribute__((vector_size(32)));
static void tsc8(void) { ALL(sc8, msc8, signed char, signed char) BITS(sc8, signed char) }
static void tsc16(void) { ALL(sc16, msc16, signed char, signed char) BITS(sc16, signed char) }
static void tsc32(void) { ALL(sc32, msc32, signed char, signed char) BITS(sc32, signed char) }
static void tuc8(void) { ALL(uc8, muc8, unsigned char, signed char) BITS(uc8, unsigned char) }
static void tuc16(void) { ALL(uc16, muc16, unsigned char, signed char) BITS(uc16, unsigned char) }
static void tuc32(void) { ALL(uc32, muc32, unsigned char, signed char) BITS(uc32, unsigned char) }
static void tss8(void) { ALL(ss8, mss8, short, short) BITS(ss8, short) }
static void tss16(void) { ALL(ss16, mss16, short, short) BITS(ss16, short) }
static void tss32(void) { ALL(ss32, mss32, short, short) BITS(ss32, short) }
static void tus8(void) { ALL(us8, mus8, unsigned short, short) BITS(us8, unsigned short) }
static void tus16(void) { ALL(us16, mus16, unsigned short, short) BITS(us16, unsigned short) }
static void tus32(void) { ALL(us32, mus32, unsigned short, short) BITS(us32, unsigned short) }
static void tsi8(void) { ALL(si8, msi8, int, int) BITS(si8, int) }
static void tsi16(void) { ALL(si16, msi16, int, int) BITS(si16, int) }
static void tsi32(void) { ALL(si32, msi32, int, int) BITS(si32, int) }
static void tui8(void) { ALL(ui8, mui8, unsigned, int) BITS(ui8, unsigned) }
static void tui16(void) { ALL(ui16, mui16, unsigned, int) BITS(ui16, unsigned) }
static void tui32(void) { ALL(ui32, mui32, unsigned, int) BITS(ui32, unsigned) }
static void tsl8(void) { ALL(sl8, msl8, long, long) BITS(sl8, long) }
static void tsl16(void) { ALL(sl16, msl16, long, long) BITS(sl16, long) }
static void tsl32(void) { ALL(sl32, msl32, long, long) BITS(sl32, long) }
static void tul8(void) { ALL(ul8, mul8, unsigned long, long) BITS(ul8, unsigned long) }
static void tul16(void) { ALL(ul16, mul16, unsigned long, long) BITS(ul16, unsigned long) }
static void tul32(void) { ALL(ul32, mul32, unsigned long, long) BITS(ul32, unsigned long) }
static void tf8(void) { ALL(f8, mf8, float, int) }
static void tf16(void) { ALL(f16, mf16, float, int) }
static void tf32(void) { ALL(f32, mf32, float, int) }
static void td8(void) { ALL(d8, md8, double, long) }
static void td16(void) { ALL(d16, md16, double, long) }
static void td32(void) { ALL(d32, md32, double, long) }
int main(void) {
  for (int r = 0; r < 200; r++) {
    for (int i = 0; i < 32; i++) { s ^= s << 13; s ^= s >> 7; s ^= s << 17; a[i] = s >> 9; b[i] = (r & 1) && (s >> 40 & 3) ? a[i] : s >> 23; }
    tsc8(); tsc16(); tsc32(); tuc8(); tuc16(); tuc32(); tss8(); tss16(); tss32(); tus8(); tus16(); tus32(); tsi8(); tsi16(); tsi32(); tui8(); tui16(); tui32(); tsl8(); tsl16(); tsl32(); tul8(); tul16(); tul32();
    for (int i = 0; i < 8; i++) { ((float *)a)[i] = (a[i] - 99) * .5f; ((float *)b)[i] = r & 1 ? ((float *)a)[i] : (float)(r * i - 300); }
    tf8(); tf16(); tf32();
    for (int i = 0; i < 4; i++) { ((double *)a)[i] = (i * r - 99) * .5; ((double *)b)[i] = r & 1 ? ((double *)a)[i] : (double)(r * i - 300); }
    td8(); td16(); td32();
  }
  printf("%ld wrong\n", bad);
  return bad != 0;
}
