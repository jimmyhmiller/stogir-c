// Valid code on the edge of the C11 constraints that stogir-cc diagnoses:
// none of it may be rejected, and it must behave as it does under clang.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef int (*binop)(int, int);
__extension__ typedef long long ext_ll;
#define cast_func(p) (__extension__ (binop)(p))

struct Node { struct Node *next; int v; };
struct WithPtrToConst { const char *name; int n; };
struct Inner { int a, b; };
struct Outer { struct Inner in; int c; };

// Tentative definitions completed later in the unit (accepted, as by clang).
static struct Late late_static;
struct Late late_ext;
struct Late { int x, y; };

// Arrays of unknown size: tentative (becomes one element) and completed later.
int unsized[];
extern int later_sized[];
int later_sized[] = {4, 5, 6};

static int add(int a, int b) { return a + b; }
static void nothing(void) {}
static void forward_void(void) { return nothing(); }
static int count_args(int n, ...) { return n; }
static int old_style();
static int old_style(a, b) int a, b; { return a * b; }

int main(void) {
  // Null pointer constants and pointer-to-_Bool are allowed.
  int *np = 0;
  char *cp = (void *)0;
  void *vp = 0L;
  _Bool has = cp;
  int *zp = (1 - 1);
  if (np || vp || zp) return 1;

  // Pointers to const can be reseated; const pointers can be written through.
  const char *s = "abc";
  s = s + 1;
  char buf[4] = "xyz";
  char *const fixed = buf;
  fixed[0] = 'q';
  struct WithPtrToConst w = {"name", 1};
  struct WithPtrToConst w2 = w;
  w2.n++;
  w = w2;

  // Struct assignment, nested and brace-elided initialization.
  struct Inner in = {1, 2};
  struct Outer o1 = {in, 3};
  struct Outer o2 = {{5, 6}, 7};
  struct Outer o3 = {8, 9, 10};
  o1 = o2;
  struct Node n2 = {0, 2}, n1 = {&n2, 1};

  // Function pointers, variadic extra arguments, old-style calls.
  binop f = add;
  binop g = &add;
  int (*h)(int, int) = f;
  forward_void();

  // Objects whose struct type was completed after their tentative definition.
  late_static.x = 1;
  late_ext.y = 2;
  unsized[0] = 11;

  // __extension__ before a cast-expression, in parentheses (Lua's loadlib.c),
  // before a statement expression, and before a block-scope declaration.
  long ext = __extension__ (long)add(2, 3);
  void *raw = (void *)add;
  binop via = cast_func(raw);
  __extension__ ({ ext += via(1, 1); });
  __extension__ ext_ll big = 1LL << 40;

  printf("%d %d %c %s %d %d\n", has, *s, fixed[0], w.name, w.n, w2.n);
  printf("%d %d %d %d %d\n", o1.in.a, o1.c, o3.in.a, o3.in.b, o3.c);
  printf("%d %d %d %d\n", n1.next->v, f(1, 2), g(3, 4), h(5, 6));
  printf("%d %d\n", count_args(3, 1, 2.5, "x"), old_style(6, 7));
  printf("%d %d %d %d %ld\n", late_static.x, late_ext.y, unsized[0], later_sized[2], ext);
  // sizeof of complete, void and function types (the last two as GNU extensions).
  printf("%zu %zu %zu %lld\n", sizeof(struct Late), sizeof(void), sizeof(main), big);
  return 0;
}
