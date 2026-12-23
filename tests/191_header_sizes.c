/* One inlined writer for headers of 32 and of 48 bytes. Only the 48-byte kind has the tag at 24..40, and the
   caller of the short one never passes that kind. No byte past an object is ever touched. */
#include <stdio.h>
#include <string.h>
typedef unsigned char V __attribute__((vector_size(16)));
typedef unsigned long long u64;
enum { SHORT, LONG = 7 };
static inline unsigned header(unsigned char *o, const unsigned char *in, u64 x, int kind, u64 *out) {
  unsigned r; V a;
  memcpy(&a, in, 16);
  memcpy(o + 24, &x, 8);
  if (kind == LONG) memcpy(o + 24, &a, 16);
  memcpy(&r, o + 28, 4);
  memcpy(o + 8, &x, 8);
  a += a;
  memcpy(o + 8, &a, 16);
  memcpy(out, o + 8, 8);
  return r;
}
__attribute__((noinline)) unsigned small(const unsigned char *in, u64 x, int kind, u64 *out) { unsigned char o[32]; return header(o, in, x, kind, out); }
__attribute__((noinline)) unsigned large(const unsigned char *in, u64 x, int kind, u64 *out) { unsigned char o[48]; return header(o, in, x, kind, out); }
int main(void) {
  unsigned char in[16] = "abcdefghijklmno"; u64 b, c;
  unsigned r = small(in, 0x123456789abcdef0ULL, SHORT, &b), s = large(in, 0x123456789abcdef0ULL, LONG, &c);
  printf("%x %llx, %x %llx\n", r, b, s, c); return 0;
}
