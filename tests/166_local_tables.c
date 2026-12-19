// A local array that starts constant and is only read may be made once; any other may not.
#include <stdio.h>
#include <string.h>

struct pair { int key; const char *name; short v[3]; };
union word { int i; unsigned char b[4]; };

int at(int i) { const int t[6] = {3, 1, 4, 1, 5, 9}; return t[i]; }
int near(int i) { int t[6] = {3, 1, 4, 1, 5, 9}; return t[i] + t[i + 1] + (i + t)[1]; }
int grid(int i, int j) { int t[3][2] = {{1, 2}, {3, 4}, {5, 6}}; return t[i][j] + *(*(t + i) + j) + (&t[i][0])[j]; }
char digit(unsigned v) { char h[] = "0123456789abcdef"; return h[v & 15]; }
const char *named(int i) { struct pair t[] = {{1, "one", {1, 2, 3}}, {.name = "two", .v = {[2] = 7}}}; return t[i].name; }
int inner(int i, int k) { struct pair t[] = {{1, "one", {1, 2, 3}}, {.name = "two", .v = {[2] = 7}}}; return t[i].v[k] + (t + i)->key; }
int halves(int i, int k) { union word t[] = {{0x01020304}, {0x05060708}}; return t[i].b[k]; }
double real(int i) { const double t[] = {0.5, -1.25, 3}; return t[i]; }
int same(const char *s) { char t[] = "a string of some length"; return strcmp(s, t) == 0; }
int head(const char *s) { char t[] = "a string"; return strncmp(s, t, 5) == 0 && memcmp(s, t, 3) == 0; }
int copied(int i) { const int t[4] = {1, 2, 3, 4}; int u[4]; memcpy(u, t, sizeof u); u[i] = 9; return u[0] + t[0]; }
struct pair whole(int i) { struct pair t[] = {{1, "one", {1, 2, 3}}, {2, "two", {4, 5, 6}}}; return t[i]; }

// Those written to, wherever that is, or whose address is seen.
int stored(int i) { int t[4] = {1, 2, 3, 4}; t[i] += 5; return t[0] * 10 + t[1]; }
int stepped(int i) { int t[4] = {1, 2, 3, 4}; t[i]++; return t[0] * 10 + t[1]; }
int below(int i) { struct pair t[2] = {{1, "one", {1, 2, 3}}}; t[i].v[1] = 8; return t[0].v[1]; }
int by_pointer(int i) { int t[4] = {1, 2, 3, 4}; int *p = t; p[i] = 7; return t[0] + t[1]; }
int by_row(int i) { int t[2][2] = {{1, 2}, {3, 4}}; int *p = t[1]; p[i] = 7; return t[1][0] + t[1][1]; }
int by_choice(int c) { int t[2] = {1, 2}, u[2] = {3, 4}; (c ? t : u)[0] = 9; return t[0] * 10 + u[0]; }
int by_copy(int i) { int t[4] = {1, 2, 3, 4}; int u[4] = {5, 6, 7, 8}; memcpy(t, u, 4 * i); return t[0] * 10 + t[1]; }
int by_chars(void) { char t[12] = "abc"; strcpy(t, "xyzw"); strcat(t, "!"); return t[0] + t[4]; }
__attribute__((noinline)) void bump(int *p) { ++*p; }
int by_call(void) { int t[3] = {1, 2, 3}; bump(&t[1]); bump(t); return t[0] * 10 + t[1]; }
#ifdef __linux__
int by_asm(void) { int t[2] = {1, 2}; __asm__("" : "+m"(t)); return t[0] + t[1]; }
#else
int by_asm(void) { return 3; }
#endif
int through_comma(int i) { int t[2] = {1, 2}; *(0, t + i) = 5; return t[0] * 10 + t[1]; }
int through_integer(int i) { int t[2] = {1, 2}; *(int *)((__UINTPTR_TYPE__)t + 4 * i) = 5; return t[0] * 10 + t[1]; }

// Each call has one of its own.
__attribute__((noinline)) int apart(int n, const int *outer) {
  const int t[2] = {1, 2};
  if (n == 0) return outer != t;
  return apart(n - 1, t);
}
const int *volatile last;
int made_again(int n) {
  int sum = 0;
  for (int i = 0; i < n; i++) { int t[3] = {1, 2, 3}; sum += t[i % 3]; t[i % 3] = 50; }
  for (int i = 0; i < n; i++) { const int t[3] = {i, 2, 3}; sum += t[0] * 100; }
  return sum;
}
int seen_volatile(int i) { volatile int t[3] = {1, 2, 3}; return t[i]; }
static inline int placed(int i, int k) { const int t[4] = {k, 2, 3, 4}; const int u[4] = {4, 3, 2, 1}; return t[i] * 10 + u[i]; }
int twice(int i) { return placed(i, 5) * 100 + placed(i + 1, 6); }
int weighed(const int *p) { const int w[4] = {1, 2, 3, 4}; int s = 0; for (int i = 0; i < 4; i++) s += p[i] * w[i]; return s; }
int compared(void) { return (strcmp("abc", "abd") < 0) + 2 * (strcmp("b", "a") > 0) + 4 * (memcmp("x1", "x2", 1) == 0) + 8 * (strncmp("abc", "abX", 2) == 0); }

int main(void) {
  int p[4] = {1, 10, 100, 1000};
  for (volatile int i = 0; i < 2; i++) {
    printf("%d %d %d %c %s %d %d %g\n", at(i + 3), near(i), grid(i, i), digit(i + 10), named(i), inner(i, 2), halves(i, 1), real(i));
    printf("%d %d %d %d %s\n", stored(i), stepped(i), below(i), by_pointer(i), whole(i).name);
    printf("%d %d %d %d %d %d\n", by_row(i), by_choice(i), by_copy(i), copied(i), through_comma(i), through_integer(i));
    printf("%d %d\n", twice(i), seen_volatile(i));
  }
  printf("%d %d %d %d\n", same("a string of some length"), same("a string"), head("a string!"), head("b string"));
  printf("%d %d %d %d %d %d %d\n", by_chars(), by_call(), by_asm(), apart(1, 0), made_again(4), weighed(p), compared());
  return 0;
}
