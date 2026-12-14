// In the Linux x86 ABI the thread pointer gives us a known segment base.
// Use offsets into our own stack objects without changing the thread pointer.
#include <stdint.h>

#if !defined(__SEG_FS) || !defined(__SEG_GS)
#error missing named address space macros
#endif
#ifdef __x86_64__
#define SEG __seg_fs
#else
#define SEG __seg_gs
#endif
#define offset(p) ((uintptr_t)(p) - (uintptr_t)__builtin_thread_pointer())
#define barrier() __asm__ volatile ("" ::: "memory")
#define noinline __attribute__((noinline))

_Static_assert(!__builtin_types_compatible_p(int __seg_fs *, int *), "FS pointer");
_Static_assert(!__builtin_types_compatible_p(int __seg_fs *, int __seg_gs *), "GS pointer");

typedef struct {
    signed char a;
    unsigned short b;
    int c;
    long long d;
    int *ordinary;
    unsigned v[3];
    unsigned x : 5;
    int y : 9;
    float f;
    double z;
} Data;

static noinline long long update(Data SEG *p, int a) {
    p->a = a;
    p->b = 65516;
    p->c = 0x7abc8123;
    p->d = 0x11223344abcdefefLL;
    unsigned SEG *v = p->v;
    v[0] = 4;
    ++*v;
    v[1] = 13;
    v[2] = p->v[1] + 9;
    p->x = 29;
    p->y = -232;
    p->f = 13.5f;
    p->z = p->f * 0.5;
    ++*p->ordinary;
    p->c += 3;
    p->d++;
    __asm__ volatile ("addl $7, %0" : "+m"(p->v[1]));
    unsigned n;
    __asm__ volatile ("movl %1, %0" : "=r"(n) : "m"(p->v[1]));
    if (n != 20 || p->x != 29 || p->y != -232) return 50;
    if (p->f != 13.5f || p->z != 6.75) return 51;
    if (p->a != -11 || p->b != 65516) return 52;
    if (v[0] != 5 || v[1] != 20 || v[2] != 22) return 53;
    return p->d;
}

typedef struct {
    short a;
    double f;
    unsigned c;
    unsigned char buf[203];
} __attribute__((packed)) Record;

static noinline Record get(Record SEG *p) { return *p; }
static noinline void put(Record SEG *p, Record x) { *p = x; }
static noinline void copy(Record SEG *to, Record SEG *from) { *to = *from; }

typedef unsigned Vec __attribute__((vector_size(16)));

static noinline unsigned lane(Vec SEG *p) {
    Vec v = {12, 24, 45, 66};
    *p = v;
    *p += v;
    (*p)[2] += 4;
    return (*p)[2];
}

int main(void) {
    int n = 23;
    Data d = {0};
    d.ordinary = &n;
    barrier();
    long long r = update((Data SEG *)offset(&d), -11);
    barrier();
    if (n != 24 || d.c != 0x7abc8126 || r != 0x11223344abcdeff0LL) return 1;
    if (d.a != -11 || d.b != 65516 || d.d != r || d.v[1] != 20) return 2;
    if (d.f != 13.5f || d.z != 6.75 || d.x != 29 || d.y != -232) return 3;

    Record a[2] = {{7, 4.5, 42}};
    Record SEG *p = (Record SEG *)offset(a);
    a[0].buf[202] = 83;
    barrier();
    copy(p + 1, p);
    Record b = get(p + 1);
    if (b.a != 7 || b.f != 4.5 || b.c != 42 || b.buf[202] != 83) return 4;
    b.buf[202] = 87;
    b.f = 72.5;
    put(p, b);
    barrier();
    if (a[0].buf[202] != 87 || a[0].f != 72.5 || a[1].buf[202] != 83) return 5;
    Vec v = {0};
    barrier();
    unsigned x = lane((Vec SEG *)offset(&v));
    barrier();
    if (x != 94 || v[2] != 94 || v[3] != 132) return 6;
    return 0;
}
