// A program with its own memcpy, memmove, memset and bzero. Whatever they copy or clear, at once
// or in a function they call, is done in them: a call of the C library's routine would be a call of
// themselves, without end. SIZE is of the records they work in, HOW how they are written.
#include <stddef.h>
#include <stdio.h>

struct record { unsigned char bytes[SIZE]; };

#if HOW == 0 // each does it all
#define HELPER static inline __attribute__((always_inline))
#else        // in functions of their own, called
#define HELPER static __attribute__((noinline))
#endif

HELPER void copy_one(struct record *d, const struct record *s) { *d = *s; }
HELPER void clear_one(struct record *d) { *d = (struct record){0}; }
HELPER void fill_one(struct record *d, int v) {
  struct record r;
  for (size_t i = 0; i < sizeof r; i++) r.bytes[i] = v;
  *d = r;
}

#define NAMED(x) NAMED_(__USER_LABEL_PREFIX__, x)
#define NAMED_(p, x) NAMED__(p, x)
#define NAMED__(p, x) #p #x

#if HOW == 2   // by asm label
#define ROUTINE(result, name, ...) \
  result own_##name(__VA_ARGS__) __asm__(NAMED(name)); \
  result own_##name(__VA_ARGS__)
#elif HOW == 3 // by alias
#define ROUTINE(result, name, ...) \
  static result own_##name(__VA_ARGS__); \
  extern __typeof__(own_##name) name __attribute__((alias("own_" #name))); \
  static __attribute__((used)) result own_##name(__VA_ARGS__)
#else
#define ROUTINE(result, name, ...) result name(__VA_ARGS__)
#endif

#if HOW == 4   // by the compiler's own, of as many bytes as there are
ROUTINE(void *, memcpy, void *restrict d, const void *restrict s, size_t n) {
  __builtin_memcpy(d, s, n);
  return d;
}
ROUTINE(void *, memmove, void *d, const void *s, size_t n) {
  __builtin_memmove(d, s, n);
  return d;
}
ROUTINE(void *, memset, void *d, int v, size_t n) {
  __builtin_memset(d, v, n);
  return d;
}
ROUTINE(void, bzero, void *d, size_t n) { __builtin_memset(d, 0, n); }
#else
ROUTINE(void *, memcpy, void *restrict d, const void *restrict s, size_t n) {
  struct record *to = d;
  const struct record *from = s;
  for (; n >= SIZE; n -= SIZE) copy_one(to++, from++);
  unsigned char *p = (unsigned char *)to;
  const unsigned char *q = (const unsigned char *)from;
  while (n--) *p++ = *q++;
  return d;
}
ROUTINE(void *, memmove, void *d, const void *s, size_t n) {
  unsigned char *p = d;
  const unsigned char *q = s;
  if (p == q) return d;
  if (p < q) {
    struct record held;
    for (; n >= SIZE; n -= SIZE, p += SIZE, q += SIZE) {
      copy_one(&held, (const struct record *)q);
      copy_one((struct record *)p, &held);
    }
    while (n--) *p++ = *q++;
  } else {
    while (n--) p[n] = q[n];
  }
  return d;
}
ROUTINE(void *, memset, void *d, int v, size_t n) {
  struct record *to = d;
  for (; n >= SIZE; n -= SIZE, to++) {
    if (v) fill_one(to, v); else clear_one(to);
  }
  for (unsigned char *p = (unsigned char *)to; n; n--) *p++ = v;
  return d;
}
ROUTINE(void, bzero, void *d, size_t n) {
  struct record *to = d;
  for (; n >= SIZE; n -= SIZE) clear_one(to++);
  for (unsigned char *p = (unsigned char *)to; n; n--) *p++ = 0;
}
#endif

// The names as anyone calls them, whatever this unit calls its own.
extern void *call_copy(void *, const void *, size_t) __asm__(NAMED(memcpy));
extern void *call_move(void *, const void *, size_t) __asm__(NAMED(memmove));
extern void *call_fill(void *, int, size_t) __asm__(NAMED(memset));
extern void call_clear(void *, size_t) __asm__(NAMED(bzero));

enum { ROOM = 3 * SIZE + 64 };
static unsigned char a[ROOM], b[ROOM], want[ROOM];

static void start(void) {
  for (int i = 0; i < ROOM; i++) {
    a[i] = i * 7 + (i >> 8);
    b[i] = want[i] = i * 13 + 5;
  }
}

static int differs(const unsigned char *got, const char *what, size_t n) {
  for (int i = 0; i < ROOM; i++)
    if (got[i] != want[i]) {
      printf("%s of %zu bytes: byte %d is %d, not %d\n", what, n, i, got[i], want[i]);
      return 1;
    }
  return 0;
}

int main(void) {
  static const size_t sizes[] = {0, 1, 15, 16, 17, 40, SIZE - 1, SIZE, SIZE + 1, 2 * SIZE + 9, 3 * SIZE};
  int bad = 0;
  for (unsigned k = 0; k < sizeof sizes / sizeof *sizes; k++) {
    size_t n = sizes[k];
    start();
    for (size_t i = 0; i < n; i++) want[i + 3] = a[i + 1];
    bad += call_copy(b + 3, a + 1, n) != b + 3;
    bad += differs(b, "memcpy", n);
    start();
    for (size_t i = 0; i < n; i++) want[i + 3] = 0xA5;
    bad += call_fill(b + 3, 0x7A5, n) != b + 3;
    bad += differs(b, "memset", n);
    start();
    for (size_t i = 0; i < n; i++) want[i + 3] = 0;
    call_fill(b + 3, 0, n);
    bad += differs(b, "memset to 0", n);
    start();
    for (size_t i = 0; i < n; i++) want[i + 3] = 0;
    call_clear(b + 3, n);
    bad += differs(b, "bzero", n);
    for (int far = -21; far <= 21; far += 7) {
      start();
      for (int i = 0; i < ROOM; i++) want[i] = a[i];
      for (size_t i = 0; i < n; i++) want[i + 24 + far] = a[i + 24];
      // (Made before any is written, as a is what is moved within.)
      bad += call_move(a + 24 + far, a + 24, n) != a + 24 + far;
      bad += differs(a, "memmove", n);
    }
  }
  return bad != 0;
}
