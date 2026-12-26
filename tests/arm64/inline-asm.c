// GNU extended asm on AArch64, macOS and Linux: what each constraint, modifier
// and operand kind gives, held against the same thing in C.
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static int bad;
#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); bad++; } } while (0)

struct pair { int a, b; };
struct three { char c[3]; };
typedef float f32x4 __attribute__((vector_size(16)));
typedef int i32x2 __attribute__((vector_size(8)));
int table[4] = {10, 20, 30, 40};
static int hidden = 77;

static inline int add(int x, int y) { int r; __asm__("add %w0, %w1, %w2" : "=r"(r) : "r"(x), "r"(y)); return r; }
static inline uint64_t reversed(uint64_t x) { __asm__("rbit %0, %0" : "+r"(x)); return x; }

static int sign(long x) {
  __asm__ goto("tbnz %0, #63, %l[minus]\n\tcbz %0, %l2" : : "r"(x) : : minus, zero);
  return 1;
minus: return -1;
zero: return 0;
}
static int numbered(int x) {
  __asm__ goto("add %w0, %w0, #1\n\tcbz %w0, %l2" : "+r"(x) : : : none);
  return x;
none: return 100 + x;
}
static __attribute__((noinline)) int recursive(int n) {
  int r;
  if (n == 0) return 0;
  __asm__("mov %w0, %w1" : "=&r"(r) : "r"(n) : "x0", "x1", "x2", "x3", "x19", "x20", "v8", "memory");
  return r + recursive(n - 1);
}
static int order(int *n) { return (*n)++; }

int main(void) {
  CHECK(add(3, 4) == 7 && add(-3, 2) == -1);
  CHECK(reversed(1) == 1ull << 63 && reversed(6) == 3ull << 61);
  { int s = 0; for (int i = 0; i < 100; i++) s = add(s, i); CHECK(s == 4950); }
  { char c = -5; long r; __asm__("mov %0, %1" : "=r"(r) : "r"((long)c)); CHECK(r == -5); }
  { signed char r; __asm__("mov %w0, #0x1ff" : "=r"(r)); CHECK(r == -1); }
  { unsigned short r; __asm__("mov %w0, #-1" : "=r"(r)); CHECK(r == 65535); }
  { _Bool r; __asm__("mov %w0, #1" : "=r"(r)); CHECK(r); }
  { int r; __asm__("mov %w0, %1" : "=r"(r) : "i"(42)); CHECK(r == 42); }
  { int r; __asm__("add %w0, %w1, %2" : "=r"(r) : "r"(1), "Ir"(4000)); CHECK(r == 4001); }
  { int big = 123456, r; __asm__("add %w0, %w1, %w2" : "=r"(r) : "r"(1), "Ir"(big)); CHECK(r == 123457); }
  { int r; __asm__("mov %w[out], %w[in]" : [out] "=r"(r) : [in] "r"(9)); CHECK(r == 9); }
  { int r = 5; __asm__("add %w0, %w0, %w1" : "=r"(r) : "0"(r)); CHECK(r == 10); }
  { int r = 5; __asm__("add %w[x], %w1, #1" : [x] "=r"(r) : "[x]"(r)); CHECK(r == 6); }
  // memory
  { int m = 1; __asm__("str %w1, %0" : "=m"(m) : "r"(8)); CHECK(m == 8); }
  { int m = 1, r; __asm__("ldr %w0, %1\n\tadd %w0, %w0, #1\n\tstr %w0, %1" : "=&r"(r), "+m"(m)); CHECK(m == 2 && r == 2); }
  { int r; __asm__("ldr %w0, %1" : "=r"(r) : "Q"(table[2])); CHECK(r == 30); }
  { int v[2] = {1, 2}; __asm__("ldp w9, w10, %0\n\tstp w10, w9, %0" : "+Q"(v) : : "w9", "w10"); CHECK(v[0] == 2 && v[1] == 1); }
  { int x = 7; __asm__ volatile("" : "=m"(x) : "m"(x)); CHECK(x == 7); }
  { int x = 7; __asm__ volatile("" : "+m,r"(x) : : "memory"); __asm__ volatile("" : "+r,m"(x)); CHECK(x == 7); }
  { int x = 7, *p = &x; __asm__("mov w9, #3\n\tstr w9, [%0]" : : "r"(p) : "x9", "memory"); CHECK(x == 3); }
  { struct three t = {{1, 2, 3}}; int r; __asm__("ldrb %w0, [%1, #2]" : "=r"(r) : "r"(&t), "m"(t)); CHECK(r == 3); }
  { __asm__ volatile("prfm pldl1keep, %0" : : "Q"(*(const char *)table)); }
  // floating point and vectors
  { double r; __asm__("fadd %d0, %d1, %d2" : "=w"(r) : "w"(1.5), "w"(2.0)); CHECK(r == 3.5); }
  { float r = 2; __asm__("fmul %s0, %s0, %s0" : "+w"(r)); CHECK(r == 4); }
  { double d = 1; uint64_t r; __asm__("fmov %0, %d1" : "=r"(r) : "w"(d)); CHECK(r == 0x3ff0000000000000ull); }
  { double d = 1; uint64_t r; __asm__("mov %0, %1" : "=r"(r) : "r"(d)); CHECK(r == 0x3ff0000000000000ull); }
  { f32x4 a = {1, 2, 3, 4}, r; __asm__("fadd %0.4s, %1.4s, %1.4s" : "=w"(r) : "w"(a)); CHECK(r[0] == 2 && r[3] == 8); }
  { f32x4 a = {1, 2, 3, 4}; __asm__("" : "+w"(a)); CHECK(a[1] == 2 && a[2] == 3); }
  { i32x2 a = {5, 6}; __asm__("add %0.2s, %0.2s, %0.2s" : "+w"(a)); CHECK(a[0] == 10 && a[1] == 12); }
  // what is not one number
  { struct pair p = {3, 4}, r; __asm__("ror %0, %1, #32" : "=r"(r) : "r"(p)); CHECK(r.a == 4 && r.b == 3); }
  // registers, conditions, symbols
  { register long a __asm__("x3") = 11; register long b __asm__("x5"); __asm__("add x5, x3, #1" : "=r"(b) : "r"(a)); CHECK(b == 12); }
  { int e, l; __asm__("cmp %w2, %w3" : "=@cceq"(e), "=@cclt"(l) : "r"(3), "r"(4)); CHECK(!e && l); }
#ifdef __APPLE__
  { int *p; __asm__("adrp %0, %1@PAGE\n\tadd %0, %0, %1@PAGEOFF" : "=r"(p) : "S"(&hidden)); CHECK(*p == 77); }
  { int *p; __asm__("adrp %0, _table@PAGE\n\tadd %0, %0, _table@PAGEOFF" : "=r"(p)); CHECK(p == table); }
#else
  { int *p; __asm__("adrp %0, %1\n\tadd %0, %0, :lo12:%1" : "=r"(p) : "S"(&hidden)); CHECK(*p == 77); }
#endif
  // text
  { long r; __asm__("mov %0, xzr\n1: add %0, %0, #1\n\tcmp %0, #5\n\tb.ne 1b" : "=&r"(r) : : "cc"); CHECK(r == 5); }
  { long r; __asm__("mov %0, #0\nL%=: add %0, %0, #1\n\ttbz %0, #2, L%=" : "=&r"(r)); CHECK(r == 4); }
  __asm__("nop");
  __asm__ volatile("yield" ::: "memory");
  // control, and what is kept over it
  CHECK(sign(5) == 1 && sign(-5) == -1 && sign(0) == 0);
  CHECK(numbered(4) == 5 && numbered(-1) == 100);
  CHECK(recursive(100) == 5050);
  { int n = 0, a[3] = {0, 0, 0}; __asm__("mov %w0, %w1" : "=r"(a[order(&n)]) : "r"(6)); CHECK(n == 1 && a[0] == 6); }
  if (!bad) puts("ok");
  return bad != 0;
}
