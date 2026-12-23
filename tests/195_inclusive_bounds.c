#include <stdio.h>
#include <limits.h>
#include <string.h>
/* Counting to `<= n` inside a loop done four columns at a time. */
float a[44][44], b[44][44], r[44][44], q[44][44];
#define FORM(name, T, CMP, FROM) \
__attribute__((noinline)) void name(int c, T n, float (*restrict r)[44], float (*restrict a)[44], float (*restrict b)[44]) { \
  for (int i = 0; i < c; i++) for (int j = 0; j < c; j++) { float s = 1; for (T k = FROM; k CMP n; k++) s += a[i][k] * b[k][j]; r[i][j] = s; } } \
__attribute__((noinline)) void name##_0(int c, T n, float (*restrict r)[44], float (*restrict a)[44], float (*restrict b)[44]) { \
  for (int i = 0; i < c; i++) for (int j = 0; j < c; j++) { volatile float s = 1; for (T k = FROM; k CMP n; k++) s += a[i][k] * b[k][j]; r[i][j] = s; } }
FORM(si, int, <=, 0) FORM(si1, int, <=, 1) FORM(ui, unsigned, <=, 0) FORM(ui2, unsigned, <=, 2)
FORM(sl, long, <=, 0) FORM(ul, unsigned long, <=, 1) FORM(sc, signed char, <=, 0) FORM(uc, unsigned char, <=, 1) FORM(ss, short, <=, 1) FORM(lt, int, <, 1)
/* What is written is what the loop inside goes over, and it may go no round. */
__attribute__((noinline)) void kept(int c, int n, float *restrict r, float (*restrict a)[44]) { for (int j = 0; j < c; j++) for (int k = 1; k <= n; k++) r[j] = r[j] + a[k][j]; }
/* A bound that is the most there is, where there is no outer round, so it still ends. */
int main(void) {
  int bad = 0;
  for (int i = 0; i < 44; i++) for (int j = 0; j < 44; j++) { a[i][j] = (i * 7 + j * 3) % 11 - 4; b[i][j] = (i * 5 + j) % 13 - 6; }
#define TRY(name, T, n) for (int c = 0; c < 14; c++) { memset(r, 0, sizeof r); memset(q, 0, sizeof q); name(c, (T)(n), r, a, b); name##_0(c, (T)(n), q, a, b); if (memcmp(r, q, sizeof r)) { bad++; printf(#name " c=%d n=%ld\n", c, (long)(n)); } }
  for (long n = -3; n < 43; n++) { TRY(si,int,n) TRY(si1,int,n) TRY(sl,long,n) TRY(sc,signed char,n) TRY(ss,short,n) TRY(lt,int,n) }
  for (long n = 0; n < 43; n++) { TRY(ui,unsigned,n) TRY(ui2,unsigned,n) TRY(ul,unsigned long,n) TRY(uc,unsigned char,n) }
  TRY(si,int,INT_MIN) TRY(si1,int,INT_MIN) TRY(sl,long,LONG_MIN)
  si(0, INT_MAX, r, a, b); ui(0, UINT_MAX, r, a, b); sl(0, LONG_MAX, r, a, b); ul(0, ULONG_MAX, r, a, b); uc(0, UCHAR_MAX, r, a, b);
  for (int c = 0; c < 14; c++) for (int n = -2; n < 43; n++) { float x[44], y[44]; for (int j = 0; j < 44; j++) x[j] = y[j] = j; kept(c, n, x, a); for (int j = 0; j < c; j++) for (int k = 1; k <= n; k++) y[j] += a[k][j]; if (memcmp(x, y, sizeof x)) { bad++; printf("kept c=%d n=%d\n", c, n); } }
  printf("%d bad\n", bad); return bad != 0;
}
