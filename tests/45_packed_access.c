// Array type completion and exact bit-field access at object boundaries.
#define _GNU_SOURCE
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#if defined(__linux__)
#include <sys/mman.h>
#include <unistd.h>
#endif

extern const int map[6];
const int map[] = { [2] = 77 };
extern const int map[];
static unsigned char data[35];
static unsigned char data[] = "test";
_Static_assert(sizeof map == 6 * sizeof(int), "prior extern bound");
_Static_assert(sizeof data == 35, "prior tentative bound");

struct __attribute__((packed)) small {
    short a, b;
    unsigned left:4, right:4, tag:3, flag:1;
};
struct __attribute__((packed)) large {
    unsigned char a;
    unsigned p:3;
    unsigned long long q:64;
    signed long long r:61;
};
_Static_assert(sizeof(struct small) == 6, "field end");
_Static_assert(sizeof(struct large) == 17, "unaligned word");
struct small entry = { 1, 2, 9, 15, 5, 1 };
struct large sample = { 17, 3, 0xbadcafed00def00dULL, -124 };

static __attribute__((noinline)) void check(volatile struct small *s, volatile struct large *t) {
    printf("%d %d %d %d %d %d\n", s->a, s->b, s->left, s->right, s->tag, s->flag);
    s->tag += 1;
    s->right = 4;
    printf("%d %d %d %d %d %d\n", s->a, s->b, s->left, s->right, s->tag, s->flag);
    unsigned long long old = t->q++;
    t->r -= 75;
    printf("%d %d %llx %llx %lld\n", t->a, t->p, old, (unsigned long long)t->q, (long long)t->r);
}

int main(void) {
    printf("%d %d %s %d\n", map[2], map[5], data, data[34]);
#if defined(__linux__)
    long n = sysconf(_SC_PAGESIZE);
    if (n <= 0) return 1;
    char *p = mmap(NULL, n*4, PROT_READ | PROT_WRITE, MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
    if (p == MAP_FAILED || mprotect(p+n, n, PROT_NONE) || mprotect(p+3*n, n, PROT_NONE)) return 2;
    struct small *s = (struct small *)(p+n-sizeof(*s));
    struct large *t = (struct large *)(p+3*n-sizeof(*t));
    memcpy(s, &entry, sizeof(*s));
    memcpy(t, &sample, sizeof(*t));
    check(s, t);
    munmap(p, n*4);
#else
    check(&entry, &sample);
#endif
    return 0;
}
