// Variable length arrays and variably modified types (C11 §6.7.6.2): runtime
// sizes, multi-dimensional arrays with variable inner bounds, pointers to
// them, parameters, typedefs, casts, and sizeof's evaluation rules.
#include <stdio.h>
#include <string.h>

static long sum2(int n, int k, int a[n][k]) {
  long s = 0;
  for (int i = 0; i < n; i++)
    for (int j = 0; j < k; j++) s += a[i][j] * (i + 1);
  return s;
}

// Bounds that read earlier parameters, a const-qualified bound, and the
// element size seen inside the callee.
static size_t row_bytes(int k, const int (*row)[k]) { return sizeof *row; }

static void fill3(int a, int b, int c, double m[a][b][c]) {
  for (int i = 0; i < a; i++)
    for (int j = 0; j < b; j++)
      for (int l = 0; l < c; l++) m[i][j][l] = i * 100 + j * 10 + l;
}

// Prototypes with unspecified bounds, then the definition.
static int trace(int n, int m[*][*]);
static int trace(int n, int m[n][n]) {
  int t = 0;
  for (int i = 0; i < n; i++) t += m[i][i];
  return t;
}

// A function pointer whose parameter is variably modified.
static int apply(int n, int (*f)(int, int m[*][*]), int m[n][n]) { return f(n, m); }

static int counter;
static int next(void) { return ++counter; }

int main(int argc, char **argv) {
  (void)argv;
  int n = argc + 2, k = argc + 3; /* 3, 4 */

  // 1-D and 2-D with a variable inner bound; storage after it is untouched.
  int v[n];
  int m[n][k];
  int canary[4] = {7, 7, 7, 7};
  for (int i = 0; i < n; i++) v[i] = i * i;
  for (int i = 0; i < n; i++)
    for (int j = 0; j < k; j++) m[i][j] = i * 10 + j;
  printf("v: %d %zu %zu\n", v[2], sizeof v, sizeof v[0]);
  printf("m: %d %d %zu %zu %zu %d\n", m[2][3], m[1][0], sizeof m, sizeof m[0], sizeof m[1][1], canary[3]);
  printf("sum2: %ld row_bytes: %zu\n", sum2(n, k, m), row_bytes(k, (const int (*)[k])m));

  // Pointers to VLAs: arithmetic, difference, increment, compound assignment.
  int (*row)[k] = m;
  int (*last)[k] = &m[n - 1];
  printf("rows: %d %d %td\n", row[1][2], (*(row + 2))[1], last - row);
  row++;
  printf("row++: %d\n", (*row)[3]);
  row += 1;
  printf("row+=1: %d\n", row[0][0]);
  row -= 2;
  printf("row-=2: %d\n", (*row)[1]);

  // A constant outer bound over a variable inner one, and three dimensions.
  int c3[3][k];
  double d3[n][2][k];
  c3[2][k - 1] = 99;
  fill3(n, 2, k, d3);
  printf("c3: %d %zu  d3: %.0f %zu %zu\n", c3[2][3], sizeof c3, d3[2][1][3], sizeof d3, sizeof d3[1]);

  // A typedef's bound is fixed when the typedef is reached.
  int t = n;
  typedef char Buf[t * 2];
  t = 100;
  Buf b1;
  printf("typedef: %zu %zu\n", sizeof(Buf), sizeof b1);

  // sizeof of a type name, and of an operand: the operand of VLA type is
  // evaluated; one of another type is not.
  int i = 0;
  size_t s1 = sizeof(int[n + 1]);
  size_t s2 = sizeof(char[next()]);
  size_t s3 = sizeof(v[i++]);
  int (*pv)[n] = &v;
  size_t s4 = sizeof(*pv);
  printf("sizeof: %zu %zu %zu %zu counter=%d i=%d\n", s1, s2, s3, s4, counter, i);

  // A cast to a pointer to a VLA type.
  int flat[12];
  for (int j = 0; j < 12; j++) flat[j] = j;
  printf("cast: %d %d\n", ((int (*)[k])flat)[2][1], (*(int (*)[n][k])flat)[1][3]);

  // Bounds evaluated again on each pass through a loop.
  for (int len = 1; len <= 4; len++) {
    char tmp[len * 8];
    memset(tmp, 'a' + len, sizeof tmp);
    printf("loop %d: %zu %c\n", len, sizeof tmp, tmp[len * 8 - 1]);
  }

  // typeof of a VLA, _Alignof of a VLA type.
  __typeof__(m) *pm = &m;
  printf("typeof: %zu %d align %zu\n", sizeof *pm, (*pm)[2][2], _Alignof(int[n]));

  // Square VLA through prototypes with [*] and a function pointer.
  int sq[n][n];
  for (int a = 0; a < n; a++)
    for (int c = 0; c < n; c++) sq[a][c] = a == c ? a + 1 : 0;
  printf("trace: %d %d\n", trace(n, sq), apply(n, trace, sq));
  return 0;
}
