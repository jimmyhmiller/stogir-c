// Atomic updates whose operand is converted (§6.5.16.2p3: E1 = E1 op (E2), as
// one read-modify-write), atomic forms Clang does not accept, and a record
// whose atomic object has padding: 3 bytes in 4 under Clang's layout (macOS),
// in 3 under GCC's (Linux).
// clang-wrong: Clang 21-23 turn `i -= 0.75` on an _Atomic int into a fetch-and-sub
// of (int)0.75, make `--b` on an _Atomic _Bool 255 (Clang 20 leaves 7 after
// `b += 7`), and reject `p += n` on an
// atomic pointer and a braced initializer for an atomic record. Their
// compare-exchange of the 3-byte record compares the expected value's padding
// byte, which is garbage, so it can fail forever; of an x86-64 long double, it
// does not give back the value it found. The expected output is GCC
// 13's, checked by hand.
// link-linux: -latomic -lpthread
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>

struct Pair { long a, b; };
struct Three { char c[3]; };

_Atomic struct Three a_three;

static void *race(void *arg) {
  (void)arg;
  for (int i = 0; i < 20000; i++) {
    struct Three t = a_three, u;
    do { u = t; u.c[0]++; u.c[2] += 2; } while (!atomic_compare_exchange_strong(&a_three, &t, u));
  }
  return 0;
}

static void three(void) {
  pthread_t t[4];
  for (int i = 0; i < 4; i++) pthread_create(&t[i], 0, race, 0);
  for (int i = 0; i < 4; i++) pthread_join(t[i], 0);
  struct Three t3 = a_three;
  printf("three %d %d %d", t3.c[0], t3.c[1], t3.c[2]);
  _Atomic struct Three th = {{1, 2, 3}};
  struct Three tw = {{1, 2, 4}}, tn = {{7, 8, 9}};
  int ok = atomic_compare_exchange_strong(&th, &tw, tn);
  printf(" cas %d tw %d %d %d", ok, tw.c[0], tw.c[1], tw.c[2]);
  ok = atomic_compare_exchange_strong(&th, &tw, tn);
  struct Three tv = th;
  printf(" cas %d now %d %d %d", ok, tv.c[0], tv.c[1], tv.c[2]);
  struct Three tx = atomic_exchange(&th, tw);
  printf(" xchg %d %d %d\n", tx.c[0], tx.c[1], tx.c[2]);
}

static void ldouble(void) {
  _Atomic long double x = 2.0L;
  long double want = 3.0L;
  int ok = atomic_compare_exchange_strong(&x, &want, 5.0L);
  printf("ldouble cas %d want %Lg", ok, want);
  ok = atomic_compare_exchange_strong(&x, &want, 5.0L);
  printf(" cas %d", ok);
  printf(" %Lg", atomic_load(&x));
  printf(" %Lg", atomic_exchange(&x, 0.5L));
  printf(" %Lg", atomic_load(&x));
  atomic_store(&x, -1.25L);
  printf(" %Lg\n", atomic_load_explicit(&x, memory_order_acquire));
}

int main(void) {
  three();
  ldouble();
  _Atomic int i = 4;
  i -= 0.75;
  printf("%d", (int)i);
  _Atomic int j = 5;
  printf(" %d", (int)(j -= 0.5));
  printf(" %d", (int)(j += 2.9));
  _Atomic unsigned u = 1;
  printf(" %u", (unsigned)(u -= 1.5));
  _Atomic unsigned char uc = 200;
  printf(" %d", (int)(uc *= 1.5));
  _Atomic long l = 10;
  printf(" %ld", (long)(l /= 4.0));
  _Atomic _Bool b = 0;
  printf(" %d", (int)--b);
  _Atomic _Bool b2 = 1;
  printf(" %d", (int)(b2 += 2));
  printf(" %d", (int)(b2 -= 1));
  printf(" %d", (int)(b2 *= 0.5));
  printf(" %d", (int)(b2 += 7));
  printf(" %d", (int)++b2);
  printf(" %d", (int)(b2 -= 1));
  int arr[8] = {0, 10, 20, 30, 40, 50, 60, 70};
  int *_Atomic p = arr;
  p += 5;
  printf(" %d", *p);
  p -= 2;
  printf(" %d", *p);
  _Atomic struct Pair pr = {3, 4};
  struct Pair q = pr;
  printf(" %ld %ld\n", q.a, q.b);
  return 0;
}
