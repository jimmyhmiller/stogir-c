// A loop that reads what it wrote the round before, and after it one that reads a table only in
// some rounds: what is asked of the table before the second is not to be asked of the first.
#include <stdio.h>
double table[256];
struct model { float *distance; unsigned count; float *literal; unsigned long bytes; };
static inline double logged(unsigned long v) { if (v < 256) return table[v]; return (double)v * 0.5; }
__attribute__((noinline)) void prepare(struct model *m) {
  float *l = m->literal, *c = m->distance, carry = 0;
  unsigned long n = m->bytes, i;
  for (i = 0; i < n; ++i) l[i + 1] = l[i] + carry;
  for (i = 0; i < m->count; ++i) c[i] = (float)logged(20 + (unsigned)i);
}
int main(void) {
  static float d[600], l[100];
  for (int i = 0; i < 256; i++) table[i] = i * 3 + 0.25;
  for (int n = 0; n < 60; n += 7) {
    struct model m = {d, n * 10, l, n};
    l[0] = n + 1;
    for (int i = 1; i < 100; i++) l[i] = -i;
    prepare(&m);
    double sum = 0;
    for (int i = 0; i < 600; i++) sum += d[i] * (i % 7 + 1);
    for (int i = 0; i < 100; i++) sum += l[i] * (i % 5 + 1);
    printf("%d %.4f\n", n, sum);
  }
}
