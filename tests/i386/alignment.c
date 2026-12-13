/* The i386 kernel calls with a four-byte stack boundary and still needs
   eight-byte atomic objects. Exercise every residue modulo 32, including
   initializers and individual accesses via a separately compiled caller. */
struct counter {
    unsigned long long value __attribute__((aligned(8)));
};

struct block {
    unsigned char bytes[13];
    unsigned int count;
} __attribute__((aligned(32)));

#ifdef PROVIDER
extern int verify(volatile struct counter *, volatile struct block *, volatile int *);

/* Repeated statement expressions in kernel macros used to consume one
   stack slot per expansion. Keep the outer object live across both inner
   expressions and check the frame fits comfortably below 1 KiB. */
#define STEP(n) ({ unsigned inner[32]; inner[0] = n; inner[0] + 1; })
#define PAIR(n) ({ unsigned a[32]; a[0] = n; \
                   unsigned t = STEP(a[0] + 1); STEP(t) + a[0]; })
static __attribute__((noinline)) int nested(unsigned n) {
    unsigned sp;
    __asm__ volatile ("movl %%esp,%0" : "=r"(sp));
    if ((unsigned)__builtin_frame_address(0) - sp > 896) return 3;
    unsigned sum = PAIR(n) + PAIR(n + 1) + PAIR(n + 2) + PAIR(n + 3);
    return sum != 8 * n + 24;
}

int run(int n) {
    if (nested(n)) return 3;
    volatile struct counter v = { 0x100000000ULL + n };
    volatile struct block b = {{2, 3}, n + 1};
    volatile int x __attribute__((aligned(16))) = n - 1;
    if (verify(&v, &b, &x)) return 1;
    ++v.value;
    ++b.count;
    x += 1;
    if (v.value != 0x100000001ULL + n || b.count != n + 2 || x != n) return 2;
    volatile struct block *p = &(struct block){{8}, n};
    return verify(&v, p, &x);
}
#else
int verify(volatile struct counter *v, volatile struct block *b, volatile int *x) {
    unsigned long a = (unsigned long)v, c = (unsigned long)b, d = (unsigned long)x;
    __asm__ volatile ("" : "+r"(a), "+r"(c), "+r"(d));
    if ((a & 7) || (c & 31) || (d & 15)) return 1;
    unsigned int n = v->value;
    if (v->value != 0x100000000ULL + n || *x != (int)n - 1) return 2;
    if (b->bytes[12]) return 3;
    if (b->bytes[0] == 8) return b->count != n - 1;
    return b->bytes[0] != 2 || b->bytes[1] != 3 || b->count != n + 1;
}

__asm__(".text\n.globl _start\n_start:\n"
        "movl $8,%esi\n"
        "1: movl %esi,%eax\ncall run\ntest %eax,%eax\njnz 2f\n"
        "subl $4,%esp\ndecl %esi\njnz 1b\n"
        "2: movl %eax,%ebx\nmovl $1,%eax\nint $0x80\n");
#endif
