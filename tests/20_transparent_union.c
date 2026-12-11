// GNU transparent_union (glibc's __SOCKADDR_ARG): a parameter of the union type
// takes an argument of any member's type, or the union itself, and is passed
// as the first member. The attribute on a typedef, after the closing brace,
// and before the tag.
#include <stdio.h>

struct A { int x; };
struct B { int y; int z; };

typedef union { struct A *a; struct B *b; const int *i; } AnyPtr __attribute__((__transparent_union__));
union __attribute__((transparent_union)) Num { int s; unsigned u; };
typedef union { long *l; void *v; } __attribute__((transparent_union)) LongPtr;

static int first(AnyPtr p) { return p.a->x; }
static unsigned bits(union Num n) { return n.u; }
static long deref(LongPtr p) { return *p.l; }
static int both(AnyPtr p, union Num n, double d) { return p.i[0] + (int)n.s + (int)d; }

int main(void) {
  struct A a = { 3 };
  struct B b = { 40, 50 };
  int k = 7;
  long l = 123456789012L;
  AnyPtr whole = { .b = &b };
  int (*fp)(AnyPtr) = first;
  printf("%d %d %d %d %d\n", first(&a), first(&b), first(&k), first(whole), fp(&b));
  printf("%u %u\n", bits(-1), bits(5u));
  printf("%ld %ld\n", deref(&l), deref((void *)&l));
  printf("%d\n", both(&k, 4, 0.5));
  return 0;
}
