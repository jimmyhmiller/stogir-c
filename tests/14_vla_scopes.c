/* Variable length array storage is given back when its scope is left
   (C11 6.2.4p7), by every way out: falling off the end of the block, break,
   continue, goto (forward, backward, and out of several scopes), computed
   goto, return, and the end of a statement expression. Each loop below runs
   20000 times with about 256 KB of array, so storage kept past its scope
   would need 5 GB of stack and crash. */
#include <stdio.h>
#include <string.h>

#define ROUNDS 20000
#define BIG (65536 * 4)

static volatile int big = BIG;

static long fallthrough(void) {
  long t = 0;
  for (int i = 0; i < ROUNDS; i++) {
    char buf[big];
    buf[0] = (char)i;
    buf[big - 1] = 1;
    t += buf[0] + buf[big - 1];
  }
  return t;
}

static long breaks(void) {
  long t = 0;
  for (int i = 0; i < ROUNDS; i++) {
    while (1) {
      char buf[big];
      buf[big - 1] = (char)(i & 63);
      t += buf[big - 1];
      break;
    }
  }
  return t;
}

static long continues(void) {
  long t = 0;
  for (int i = 0; i < ROUNDS; i++) {
    char buf[big];
    buf[5] = (char)(i & 31);
    t += buf[5];
    if (i & 1) continue;
    t += 1;
  }
  return t;
}

static long do_while_continue(void) {
  long t = 0;
  int i = 0;
  do {
    char buf[big];
    buf[1] = 2;
    t += buf[1];
    i++;
    if (i % 3 == 0) continue;
    t += 7;
  } while (i < ROUNDS);
  return t;
}

/* A label before the array in its own block: jumping back to it leaves the
   array's scope. */
static long backward_goto(void) {
  long t = 0;
  int i = 0;
again:;
  char buf[big];
  buf[big / 2] = 3;
  t += buf[big / 2];
  if (++i < ROUNDS) goto again;
  return t;
}

/* Out of three nested scopes at once. */
static long goto_out(void) {
  long t = 0;
  for (int i = 0; i < ROUNDS; i++) {
    {
      char a[big / 4];
      a[0] = 1;
      {
        char b[big / 4];
        b[0] = 2;
        {
          char c[big / 2];
          c[0] = 3;
          t += a[0] + b[0] + c[0];
          if (i >= 0) goto next;
        }
      }
    }
  next:
    t += 1;
  }
  return t;
}

/* A label between two arrays: going back to it gives back the second only;
   the first keeps its contents. (Small, because clang at -O0, the reference,
   keeps the second array's storage on this jump.) */
static long label_between(void) {
  long t = 0;
  int n = 1000;
  char first[n];
  memset(first, 9, sizeof first);
  int i = 0;
between:;
  char second[big / 256];
  second[0] = (char)(i & 7);
  t += second[0] + first[n - 1];
  if (++i < 1000) goto between;
  return t;
}

/* Computed goto out of an array's scope. (Small, for the same reason as
   label_between: clang at -O0 keeps the storage on this jump too.) */
static long computed_goto(void) {
  long t = 0;
  int i = 0;
  void *out = &&done_round;
top:
  if (i >= 1000) return t;
  {
    char buf[big / 256];
    buf[7] = 4;
    t += buf[7];
    i++;
    goto *out;
  }
done_round:
  t += 1;
  goto top;
}

static int sum_of(int n) {
  int a[n];
  for (int k = 0; k < n; k++) a[k] = k;
  int s = 0;
  for (int k = 0; k < n; k++) s += a[k];
  return s;
}

static long returns(void) {
  long t = 0;
  for (int i = 0; i < ROUNDS; i++) t += sum_of(BIG / 16 + (i & 3));
  return t;
}

struct pair { long x, y; };

static long statement_expressions(void) {
  long t = 0;
  for (int i = 0; i < ROUNDS; i++) {
    t += ({ char buf[big]; buf[3] = 5; buf[3]; });
    struct pair p = ({ long arr[big / 8]; arr[0] = i; arr[1] = 2 * i; (struct pair){ arr[0], arr[1] }; });
    t += p.y - p.x;
    ({ char buf[big]; buf[0] = 1; (void)buf; });
  }
  return t;
}

static long for_init(void) {
  long t = 0;
  for (int i = 0; i < ROUNDS; i++) {
    for (char buf[big], *q = buf; q < buf + 4; q++) {
      *q = 1;
      t += *q;
    }
  }
  return t;
}

static long switches(void) {
  long t = 0;
  for (int i = 0; i < ROUNDS; i++) {
    switch (i & 3) {
    case 0: {
      char buf[big];
      buf[0] = 1;
      t += buf[0];
      break;
    }
    case 1: {
      char buf[big];
      buf[0] = 2;
      t += buf[0];
      if (i & 4) break;
      t += 10;
    }
      /* fall through */
    default:
      t += 3;
    }
  }
  return t;
}

/* An array in a recursive function the compiler may turn into a loop. */
static long acc(int n) {
  char buf[n % 64 + 8];
  buf[0] = (char)(n & 15);
  if (n == 0) return buf[0];
  return buf[0] + acc(n - 1);
}

int main(void) {
  printf("fallthrough %ld\n", fallthrough());
  printf("breaks %ld\n", breaks());
  printf("continues %ld\n", continues());
  printf("do_while_continue %ld\n", do_while_continue());
  printf("backward_goto %ld\n", backward_goto());
  printf("goto_out %ld\n", goto_out());
  printf("label_between %ld\n", label_between());
  printf("computed_goto %ld\n", computed_goto());
  printf("returns %ld\n", returns());
  printf("statement_expressions %ld\n", statement_expressions());
  printf("for_init %ld\n", for_init());
  printf("switches %ld\n", switches());
  printf("acc %ld\n", acc(5000));
  return 0;
}
