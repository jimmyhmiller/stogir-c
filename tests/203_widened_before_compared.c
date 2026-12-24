/* The least or the most, kept in fewer bits than it is compared in, and widened as the other kind
   of number: 40000 in an unsigned short is more than 7, in lanes compared by the sign it is less. */
#include <stdio.h>
#define K __attribute__((noinline))
K unsigned short f(const short *a, const short *b, short *restrict c, int n, unsigned short m) {
  int q = 0; for (int i = 0; i < n; i++) if (b[i]) q = a[i];
  for (int i = 0; i < n; i++) { c[i] = b[i] + 1; m = q > m ? q : m; } return m; }
K unsigned char f8(const signed char *a, const signed char *b, signed char *restrict c, int n, unsigned char m) {
  int q = 0; for (int i = 0; i < n; i++) if (b[i]) q = a[i];
  for (int i = 0; i < n; i++) { c[i] = b[i] + 1; m = q > m ? q : m; } return m; }
K unsigned short g(const short *a, int n, unsigned short m) { for (int i = 0; i < n; i++) { int q = a[i]; m = q > m ? q : m; } return m; }
K unsigned short g2(const short *a, int n, unsigned short m) { for (int i = 0; i < n; i++) { int q = a[i]; if (q > (int)m) m = q; } return m; }
K short h(const unsigned short *a, int n, short m) { for (int i = 0; i < n; i++) { unsigned q = a[i]; m = q > (unsigned)m ? q : (unsigned)m; } return m; }
K short h2(const unsigned short *a, int n, short m) { for (int i = 0; i < n; i++) { unsigned q = a[i]&0x7fff; m = q > (unsigned)m ? (unsigned)m : q; } return m; }
K void o(long *o, long n, long k) { for (long i = 0; i < n; i++) o[i] = i < k ? i : k; }
int main(void) { short a[64], b[64], c[64]; signed char d[64], e[64], z[64]; long l[64];
  for (int i = 0; i < 64; i++) { a[i] = i & 7; b[i] = 1; d[i] = i & 7; e[i] = 1; }
  printf("%d %d %d %d ", f(a, b, c, 64, 40000), f8(d, e, z, 64, 200), g(a, 64, 40000), g2(a, 64, 40000));
  printf("%d %d ", h((unsigned short *)a, 64, -5), h2((unsigned short *)a, 64, -5)); o(l, 64, 9); printf("%ld %ld\n", l[5], l[63]); }
