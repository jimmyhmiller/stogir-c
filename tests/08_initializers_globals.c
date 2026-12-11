// Test 08: C11 initializers, brace elision, partial zero-fill, exact-length char arrays,
// unions, self-referential globals, tentative definitions, global fn/string tables,
// file-scope compound literals.
#include <string.h>

// Brace elision in multi-dimensional arrays & nested structs
int g_mat[2][3] = { 1, 2, 3, 4, 5, 6 };
struct Inner { int a; int b; };
struct Outer { struct Inner in; int c; };
struct Outer g_out = { 10, 20, 30 };

// Exact-length char array without NUL (C11 6.7.9p14)
char g_exact[3] = "abc";
char g_padded[6] = "hi";

// Self-referential global structs
struct Node {
  int val;
  struct Node *next;
};
extern struct Node g_n2;
struct Node g_n1 = { 11, &g_n2 };
struct Node g_n2 = { 22, &g_n1 };

// Tentative definitions (C11 6.9.2)
int g_tent;
int g_tent;
int g_tent = 77;
int g_zero_tent;

// Global string pointer table & function pointer table
const char *g_words[] = { "alpha", "beta", "gamma" };
static int inc1(int x) { return x + 1; }
static int inc2(int x) { return x + 2; }
int (*g_fns[])(int) = { inc1, inc2 };

// Union initialization (first member and designated)
union U { int i; double d; char bytes[8]; };
union U g_u1 = { 0x12345678 };
union U g_u2 = { .d = 3.5 };

// File-scope compound literal pointer
int *g_cl_ptr = (int[]){ 100, 200, 300 };

int main(void) {
  if (g_mat[0][0] != 1 || g_mat[0][2] != 3 || g_mat[1][0] != 4 || g_mat[1][2] != 6) return 1;
  if (g_out.in.a != 10 || g_out.in.b != 20 || g_out.c != 30) return 2;
  if (g_exact[0] != 'a' || g_exact[1] != 'b' || g_exact[2] != 'c') return 3;
  if (g_padded[0] != 'h' || g_padded[1] != 'i' || g_padded[2] != 0 || g_padded[5] != 0) return 4;
  if (g_n1.next->val != 22 || g_n2.next->val != 11) return 5;
  if (g_tent != 77 || g_zero_tent != 0) return 6;
  if (strcmp(g_words[0], "alpha") != 0 || strcmp(g_words[2], "gamma") != 0) return 7;
  if (g_fns[0](10) != 11 || g_fns[1](10) != 12) return 8;
  if (g_u1.i != 0x12345678 || g_u2.d != 3.5) return 9;
  if (g_cl_ptr[0] != 100 || g_cl_ptr[1] != 200 || g_cl_ptr[2] != 300) return 10;

  // Local brace elision & partial zero-fill
  int loc[6] = { 5, 6 };
  if (loc[0] != 5 || loc[1] != 6 || loc[2] != 0 || loc[5] != 0) return 11;
  struct Outer lo = { 1, 2, 3 };
  if (lo.in.a != 1 || lo.in.b != 2 || lo.c != 3) return 12;

  return 0;
}
