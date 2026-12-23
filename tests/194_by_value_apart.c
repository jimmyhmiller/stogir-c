#include <stdio.h>
#include <string.h>
/* A record given by its value is a copy that only the function called can get at, unless it gives the
   address away. What is given back goes to where the caller says, which may be where the copy was from. */
#define KEEP __attribute__((noinline))
#define IN static inline __attribute__((always_inline))
static unsigned long all = 14695981039346656037ul;
static void add(const void *p, int n) { const unsigned char *c = p; while (n--) all = (all ^ *c++) * 1099511628211ul; }
#define FORMS(N) \
typedef struct { int a[N]; } __attribute__((may_alias)) R##N; \
typedef struct { int head; R##N in[3]; int tail; } O##N; \
static R##N *given##N; \
KEEP void poke##N(int k) { given##N->a[k % N] += 1000 + k; } \
KEEP R##N same_c##N(R##N p) { return p; } \
IN R##N same_i##N(R##N p) { return p; } \
KEEP R##N turn_c##N(R##N p) { R##N q = p; q.a[0] = p.a[N - 1]; q.a[N - 1] = p.a[0] + 1; return q; } \
IN R##N turn_i##N(R##N p) { R##N q = p; q.a[0] = p.a[N - 1]; q.a[N - 1] = p.a[0] + 1; return q; } \
KEEP R##N down_c##N(R##N p) { R##N q; for (int i = 0; i < N; i++) q.a[i] = p.a[N - 1 - i]; return q; } \
IN R##N down_i##N(R##N p) { R##N q; for (int i = 0; i < N; i++) q.a[i] = p.a[N - 1 - i]; return q; } \
/* Written after it is copied, before that is given back. */ \
KEEP R##N late_c##N(R##N p) { R##N q = p; p.a[1] = 7; q.a[2] += p.a[1]; return q; } \
IN R##N late_i##N(R##N p) { R##N q = p; p.a[1] = 7; q.a[2] += p.a[1]; return q; } \
/* The address given away: before the copy, after it, and round a loop. */ \
KEEP R##N away_c##N(R##N p) { given##N = &p; poke##N(1); R##N q = p; poke##N(2); q.a[3] ^= p.a[2]; return q; } \
IN R##N away_i##N(R##N p) { given##N = &p; poke##N(1); R##N q = p; poke##N(2); q.a[3] ^= p.a[2]; return q; } \
KEEP R##N after_c##N(R##N p) { R##N q = p; given##N = &p; poke##N(0); q.a[1] += p.a[0]; return q; } \
KEEP R##N round_c##N(R##N p, int n) { R##N q = p; for (int i = 0; i < n; i++) { if (i == 1) given##N = &p; if (i > 1) poke##N(i); q = p; p.a[i % N] ^= q.a[(i + 1) % N]; } return q; } \
IN R##N round_i##N(R##N p, int n) { R##N q = p; for (int i = 0; i < n; i++) { if (i == 1) given##N = &p; if (i > 1) poke##N(i); q = p; p.a[i % N] ^= q.a[(i + 1) % N]; } return q; } \
KEEP R##N nest_c##N(R##N p) { given##N = &p; R##N q = turn_c##N(same_i##N(p)); poke##N(4); p = turn_i##N(p); q.a[2] -= p.a[0]; return same_c##N(q); } \
KEEP void to##N(R##N *r, R##N p) { *r = p; r->a[0] ^= p.a[1]; } \
IN void to_i##N(R##N *r, R##N p) { *r = p; r->a[0] ^= p.a[1]; } \
KEEP void both##N(R##N *r, R##N *s, R##N p) { *r = p; *s = *r; r->a[1] = p.a[2]; *s = p; s->a[2] = r->a[1]; } \
static void fill##N(O##N *o) { int *x = (int *)o; for (unsigned i = 0; i < sizeof *o / 4; i++) x[i] = (int)(i * 2654435761u >> 3); } \
KEEP void use##N(O##N *o, int i, int n) { \
  o->in[0] = turn_c##N(o->in[0]); add(o, sizeof *o); o->in[1] = turn_i##N(o->in[1]); add(o, sizeof *o); \
  o->in[i] = down_c##N(o->in[i]); add(o, sizeof *o); o->in[i] = down_i##N(o->in[i]); add(o, sizeof *o); \
  o->in[2] = down_i##N(turn_c##N(o->in[2])); add(o, sizeof *o); o->in[2] = turn_c##N(down_i##N(same_i##N(o->in[2]))); add(o, sizeof *o); \
  o->in[i] = same_i##N(o->in[i]); o->in[i] = same_c##N(same_i##N(o->in[i])); add(o, sizeof *o); \
  o->in[0] = late_c##N(o->in[0]); o->in[1] = late_i##N(o->in[1]); add(o, sizeof *o); \
  o->in[i] = away_c##N(o->in[i]); add(o, sizeof *o); o->in[i] = away_i##N(o->in[i]); add(o, sizeof *o); \
  o->in[i] = after_c##N(o->in[i]); o->in[0] = round_c##N(o->in[0], n); o->in[1] = round_i##N(o->in[1], n); add(o, sizeof *o); \
  o->in[2] = nest_c##N(o->in[2]); add(o, sizeof *o); \
  to##N(&o->in[i], o->in[i]); to_i##N(&o->in[i], o->in[i]); both##N(&o->in[0], &o->in[1], o->in[0]); both##N(&o->in[i], &o->in[i], o->in[i]); add(o, sizeof *o); \
  /* Partly over itself: what is given back is a value, and then goes there. */ \
  for (int k = 0; k <= N; k++) { int *x = (int *)o; R##N *f = (R##N *)(x + 3), *t = (R##N *)(x + k); \
    *t = same_i##N(*f); add(o, sizeof *o); *f = same_c##N(*t); add(o, sizeof *o); *t = turn_i##N(*f); add(o, sizeof *o); \
    *f = down_i##N(same_i##N(*t)); add(o, sizeof *o); to_i##N(t, *f); to##N(f, *t); add(o, sizeof *o); *t = away_i##N(*f); add(o, sizeof *o); } \
} \
static void run##N(void) { static O##N o; for (int i = 0; i < 3; i++) { fill##N(&o); use##N(&o, i, 5 + i); } printf("%d: %016lx\n", N, all); }
FORMS(5) FORMS(6) FORMS(9) FORMS(16) FORMS(17) FORMS(34) FORMS(66)
int main(void) { run5(); run6(); run9(); run16(); run17(); run34(); run66(); return 0; }
