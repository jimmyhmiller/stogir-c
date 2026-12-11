// Atomic objects (C11 §6.2.6.1p9, §6.5.2.4p2, §6.5.16.2p3, §7.17): plain reads,
// writes, ++/-- and compound assignment of an _Atomic object are atomic, for
// every size: one instruction for 1, 2, 4 and 8 bytes, the generic library
// routines for the rest (long double on x86-64, __int128, larger records).
// A record whose atomic object has padding is in 18_atomic_conversions.c.
// Threads race on each kind; a lost update changes the totals.
// link-linux: -latomic -lpthread
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>

#define THREADS 4
#define ROUNDS 20000

struct Pair { long a, b; };          // 16 bytes
struct Mixed { int i; float f; };    // 8 bytes, a record in one instruction
struct Big { long v[5]; };           // 40 bytes

_Atomic char a_char;
_Atomic short a_short;
_Atomic int a_int;
_Atomic unsigned a_mul = 1;
_Atomic unsigned long a_bits;
_Atomic unsigned a_flip;
_Atomic long long a_ll;
_Atomic _Bool a_bool;
_Atomic float a_float;
_Atomic double a_double;
_Atomic long double a_ldouble;
_Atomic __int128 a_i128;
int array[THREADS * ROUNDS + 1];
int *_Atomic a_ptr = array;
_Atomic struct Pair a_pair;
_Atomic struct Mixed a_mixed;
_Atomic struct Big a_big;

static void *race(void *arg) {
  long id = (long)arg;
  for (int i = 0; i < ROUNDS; i++) {
    a_char++;
    a_short -= 3;
    a_int += 2;
    --a_int;
    a_mul *= 3;
    a_bits |= 1ul << (id * 8 + (i & 7));
    a_flip ^= 0x5a5a5a5au;
    a_ll += 1000000007;
    a_bool = 1;
    a_float += 1.0f;
    a_double += 0.5;
    a_ldouble += 0.25L;
    a_i128 += (__int128)1 << 64;
    a_ptr++;

    struct Pair p = a_pair, q;
    do { q.a = p.a + 1; q.b = p.b + 2; } while (!atomic_compare_exchange_weak(&a_pair, &p, q));

    struct Mixed m = atomic_load(&a_mixed), n;
    do { n.i = m.i + 1; n.f = m.f + 1.0f; } while (!atomic_compare_exchange_strong(&a_mixed, &m, n));

    struct Big b = a_big, c;
    do { c = b; for (int k = 0; k < 5; k++) c.v[k] += k; } while (!atomic_compare_exchange_weak(&a_big, &b, c));
  }
  return 0;
}

static void threaded(void) {
  pthread_t t[THREADS];
  for (long i = 0; i < THREADS; i++) pthread_create(&t[i], 0, race, (void *)i);
  for (int i = 0; i < THREADS; i++) pthread_join(t[i], 0);
  struct Pair p = a_pair;
  struct Mixed m = a_mixed;
  struct Big b = a_big;
  __int128 big = a_i128;
  printf("char %d short %d int %d mul %u bits %lx flip %x ll %lld bool %d\n",
         a_char, a_short, a_int, a_mul, a_bits, a_flip, a_ll, a_bool);
  // (Clang passes an _Atomic float to printf unpromoted, so it is converted here.)
  printf("float %.1f double %.1f ldouble %.2Lf i128 %llx:%llx ptr %ld\n",
         (double)a_float, (double)a_double, (long double)a_ldouble, (unsigned long long)(big >> 64),
         (unsigned long long)big, (long)(a_ptr - array));
  printf("pair %ld %ld mixed %d %.1f big %ld %ld %ld\n", p.a, p.b, m.i, m.f, b.v[0], b.v[1], b.v[4]);
}

// The values the expressions give, and conversions inside compound assignment.
// Each update is a statement of its own: two in one call's arguments would be
// unsequenced (§6.5p2).
#define SHOW(fmt, e) printf(" " fmt, e)
static void values(void) {
  _Atomic int i = 5;
  printf("int");
  SHOW("%d", i++); SHOW("%d", ++i); SHOW("%d", i--); SHOW("%d", --i); SHOW("%d", (int)i);
  SHOW("%d", (int)(i += 1.5)); SHOW("%d", (int)(i *= 3)); SHOW("%d", (int)(i /= 2));
  SHOW("%d", (int)(i %= 4)); SHOW("%d", (int)(i <<= 3)); SHOW("%d", (int)(i >>= 1));
  SHOW("%d", (int)(i -= 1)); SHOW("%d", (int)(i |= 0x30)); SHOW("%d", (int)(i ^= 0x11));
  _Atomic signed char c = 100;
  printf("\nchar");
  SHOW("%d", (int)(c += 100)); SHOW("%d", (int)(c -= 1000)); SHOW("%d", (int)(c &= 0x0f));
  _Atomic unsigned char uc = 250;
  SHOW("%d", uc++); SHOW("%d", (int)++uc); SHOW("%d", (int)(uc += 10));
  _Atomic _Bool b = 0;
  printf("\nbool");
  SHOW("%d", b++); SHOW("%d", (int)b); SHOW("%d", b--); SHOW("%d", (int)b);
  _Atomic float f = 1.5f;
  printf("\nfloat");
  SHOW("%.2f", (double)f++); SHOW("%.2f", (double)(f *= 2.5f)); SHOW("%.2f", (double)(f -= 1));
  SHOW("%.2f", (double)(f /= 4)); SHOW("%.2f", (double)--f);
  _Atomic double d = 0.1;
  printf("\ndouble");
  SHOW("%.17g", d += 0.2); SHOW("%.17g", d /= 3); SHOW("%.17g", --d); SHOW("%.17g", d++); SHOW("%.17g", (double)d);
  _Atomic long double ld = 1.0L / 3;
  printf("\nldouble");
  SHOW("%.21Lg", (long double)ld); SHOW("%.21Lg", (long double)(ld *= 3)); SHOW("%.21Lg", ld++);
  SHOW("%.21Lg", (long double)ld); SHOW("%.21Lg", (long double)(ld /= 7)); SHOW("%.21Lg", (long double)--ld);
  SHOW("%d", (int)(ld > 0)); SHOW("%d", (int)(ld < 0));
  printf("\n");
  _Atomic __int128 w = -1;
  w += 2;
  __int128 wv = w++;
  printf("i128 %lld %lld\n", (long long)wv, (long long)w);
  int arr[8] = {0, 10, 20, 30, 40, 50, 60, 70};
  int *_Atomic p = arr;
  // (Clang rejects `p += n` on an atomic pointer, which §6.5.16.2p1 allows.)
  ++p;
  ++p;
  ++p;
  int *was = p++;
  printf("p %d %d", *was, *p);
  p--;
  --p;
  printf(" %d", *p);
  printf(" fetch_add %d", *atomic_fetch_add(&p, 4));
  printf(" fetch_sub %d", *atomic_fetch_sub(&p, 1));
  printf(" now %d\n", *p);
}

// The atomic functions, on every kind of object; compare-exchange that fails
// gives back what the object held.
static void functions(void) {
  _Atomic long l = 7;
  long e = 8;
  int ok = atomic_compare_exchange_strong(&l, &e, 9);
  printf("long cas %d e %ld l %ld", ok, e, (long)l);
  ok = atomic_compare_exchange_strong(&l, &e, 9);
  printf(" cas %d l %ld", ok, (long)l);
  SHOW("%ld", atomic_exchange(&l, -3)); SHOW("%ld", atomic_load(&l)); SHOW("%lx", atomic_fetch_or(&l, 0xf0));
  SHOW("%lx", atomic_fetch_and(&l, 0x3c)); SHOW("%lx", atomic_fetch_xor(&l, 0xff)); SHOW("%lx", (long)l);
  SHOW("%ld", atomic_fetch_add(&l, 100)); SHOW("%ld", atomic_fetch_sub(&l, 1000)); SHOW("%ld\n", (long)l);

  _Atomic double y = 1.0;
  double dw = 1.0;
  ok = atomic_compare_exchange_weak(&y, &dw, 2.0);
  printf("double cas %d", ok);
  SHOW("%g", atomic_load(&y)); SHOW("%g", atomic_exchange(&y, 4.5)); SHOW("%g\n", (double)y);

  // (Clang rejects a braced initializer for an atomic record.)
  _Atomic struct Pair pr = (struct Pair){1, 2};
  struct Pair pw = {1, 3}, pn = {5, 6};
  ok = atomic_compare_exchange_strong(&pr, &pw, pn);
  printf("pair cas %d pw %ld %ld", ok, pw.a, pw.b);
  ok = atomic_compare_exchange_strong(&pr, &pw, pn);
  struct Pair pv = atomic_exchange(&pr, ((struct Pair){9, 8}));
  struct Pair pz = pr;
  printf(" cas %d old %ld %ld now %ld %ld\n", ok, pv.a, pv.b, pz.a, pz.b);

  // GNU builtins on objects that are not _Atomic.
  int plain = 10;
  printf("gnu %d", __atomic_fetch_add(&plain, 5, __ATOMIC_SEQ_CST));
  printf(" %d", __atomic_load_n(&plain, __ATOMIC_RELAXED));
  printf(" %d", __atomic_exchange_n(&plain, 3, __ATOMIC_SEQ_CST));
  int expect = 3;
  printf(" %d", __atomic_compare_exchange_n(&plain, &expect, 11, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST));
  printf(" %d", __sync_val_compare_and_swap(&plain, 11, 12));
  printf(" %d", __sync_bool_compare_and_swap(&plain, 11, 13));
  printf(" %d", __sync_fetch_and_sub(&plain, 2));
  printf(" %d\n", plain);
  char bytes[4] = "abc";
  char *bp = bytes;
  __atomic_fetch_add(&bp, 2, __ATOMIC_SEQ_CST);  // GCC's adds bytes
  printf("gnu ptr %c\n", *bp);
}

int main(void) {
  threaded();
  values();
  functions();
  return 0;
}
