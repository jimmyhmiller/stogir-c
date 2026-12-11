// Test 07: C11 declarators, typedef/tag shadowing, K&R functions, parameter decay,
// nested pointers-to-arrays & arrays-of-function-pointers.
#include <stddef.h>

typedef int my_t;

static int test_typedef_shadow(void) {
  my_t a = 10;
  {
    int my_t = 25; // variable shadows outer typedef name!
    a += my_t;
  }
  my_t b = 7; // outer typedef visible again!
  return a + b; // 42
}

struct Tag { int a; };

static int test_tag_shadow(void) {
  struct Tag outer = { 100 };
  int res = outer.a;
  {
    struct Tag { double x; double y; }; // shadows outer struct Tag
    struct Tag inner = { 1.5, 2.5 };
    res += (int)(inner.x + inner.y);
    if (sizeof(struct Tag) != 16) return -1;
  }
  if (sizeof(struct Tag) != 4) return -2;
  return res; // 104
}

// Pointer to array of 3 ints
static int sum_row(int (*row)[3]) {
  return (*row)[0] + (*row)[1] + (*row)[2];
}

// Array of function pointers
static int f0(int x) { return x + 1; }
static int f1(int x) { return x * 2; }
static int f2(int x) { return x * x; }

// Array parameter decay (C11 6.7.6.3p7)
static size_t param_sizeof(int a[static 10]) {
  return sizeof(a);
}

// K&R old-style function definition
static int kr_combine(a, b, c)
  int a;
  short b;
  long c;
{
  return a + b + (int)c;
}

// typedef of array type
typedef int vec3_t[3];

int main(void) {
  if (test_typedef_shadow() != 42) return 1;
  if (test_tag_shadow() != 104) return 2;

  int mat[2][3] = { { 1, 2, 3 }, { 10, 20, 30 } };
  if (sum_row(&mat[0]) != 6) return 3;
  if (sum_row(&mat[1]) != 60) return 4;

  int (*ops[3])(int) = { f0, f1, f2 };
  if (ops[0](5) != 6 || ops[1](5) != 10 || ops[2](5) != 25) return 5;

  int buf[10] = { 0 };
  if (param_sizeof(buf) != sizeof(int *)) return 6;

  if (kr_combine(10, -3, 100L) != 107) return 7;

  vec3_t v = { 4, 5, 6 };
  if (sizeof(v) != 12 || v[0] + v[1] + v[2] != 15) return 8;

  return 0;
}
