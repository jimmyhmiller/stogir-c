// Locals of blocks never alive at once may share storage; locals whose blocks
// nest, and values a statement expression gives after its block, must not.
#include <stdio.h>
#include <string.h>

struct Pair { long a, b; };

static long sum_pairs(struct Pair x, struct Pair y) { return x.a * 1000 + x.b * 100 + y.a * 10 + y.b; }
static void put(long *p, long v) { *p = v; }
static long get(const long *p) { return *p; }

static long cases(int op) {
  long acc = 0;
  switch (op) {
    case 0: { long r; put(&r, 11); acc += get(&r); break; }
    case 1: { long r; put(&r, 22); { long q; put(&q, 3); acc += get(&q); } acc += get(&r); break; }
    case 2: { char buf[16]; strcpy(buf, "abc"); { char other[16]; strcpy(other, "xy"); acc += (long)strlen(buf) * 10 + (long)strlen(other); } break; }
    default: { struct Pair p = { 5, 6 }; struct Pair *pp = &p; acc += pp->a + pp->b; }
  }
  return acc;
}

int main(void) {
  // Two statement expressions in one call: each one's record is read after
  // its block, while the other's block runs.
  printf("%ld\n", sum_pairs(({ struct Pair a = { 1, 2 }; a; }), ({ struct Pair b = { 3, 4 }; b; })));

  // An outer local stays intact while sibling inner blocks come and go.
  long outer = 7;
  long *keep = &outer;
  for (int i = 0; i < 3; i++) {
    { long t[4]; for (int k = 0; k < 4; k++) t[k] = i * 10 + k; *keep += t[3]; }
    { long u[4]; memset(u, 0xff, sizeof u); *keep += (u[0] == -1); }
  }
  printf("%ld\n", outer);

  long total = 0;
  for (int op = 0; op < 4; op++) total = total * 100 + cases(op);
  printf("%ld\n", total);

  // A pointer to a local of an enclosing block, used inside a nested one.
  {
    long base[3] = { 100, 200, 300 };
    long *bp = base;
    { long other[3] = { 1, 2, 3 }; bp[1] += other[2]; }
    { long more[3]; put(&more[0], 9); bp[2] += more[0]; }
    printf("%ld %ld %ld\n", base[0], base[1], base[2]);
  }

  // goto into a block: the object is alive there.
  int n = 0;
  goto inside;
  {
    long v;
  inside:
    put(&v, 41);
    n = (int)get(&v) + 1;
  }
  printf("%d\n", n);
  return 0;
}
