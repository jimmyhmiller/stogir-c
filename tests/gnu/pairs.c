/* General-register operands wider than the target word. */
typedef __complex__ long long pair;
typedef struct { unsigned a, b, c, d; } record;

static pair values[2];
static int called;
static pair *next(void) { ++called; return &values[1]; }

int main(void) {
    __real__ values[1] = 0x1122334455667788LL;
    __imag__ values[1] = 0x13579bdf2468ace0LL;
    __asm__ volatile("" : "+r"(*next()));
    if (called != 1 || __real__ values[1] != 0x1122334455667788LL ||
            __imag__ values[1] != 0x13579bdf2468ace0LL) return 1;

    record a = {1,2,3,4}, b;
    __asm__ volatile("" : "=r"(b) : "0"(a));
    if (b.a != 1 || b.b != 2 || b.c != 3 || b.d != 4) return 2;
#if __SIZEOF_POINTER__ == 8
    unsigned __int128 x = ((unsigned __int128)23 << 64) + 19;
    __asm__ volatile("addq $3,%%rax\n\tadcq $5,%%rdx" : "+A"(x) : : "cc");
    if ((unsigned long long)x != 22 || (unsigned long long)(x >> 64) != 28) return 3;
#else
    unsigned long long x = ((unsigned long long)23 << 32) + 19;
    __asm__ volatile("addl $3,%%eax\n\tadcl $5,%%edx" : "+A"(x) : : "cc");
    if ((unsigned)x != 22 || (unsigned)(x >> 32) != 28) return 3;
#endif
    unsigned long low;
    __asm__ volatile("" : "=r"(low) : "0"(x));
    if (low != 22) return 4;
    return 0;
}
