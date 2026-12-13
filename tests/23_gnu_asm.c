#include <stdio.h>

#if defined(__x86_64__) && defined(__linux__)
// The declaration is external in C, but the assembly definition is local.
extern int local_asm(int);
__asm__(".pushsection .text.local,\"ax\"\n"
        ".type local_asm,@function\n"
        "local_asm: leal 3(%rdi), %eax\n"
        "ret\n.size local_asm,.-local_asm\n"
        ".popsection");

static int * __attribute__((used, section(".test.pointer"))) address;
static int number __attribute__((section(".test.data"))) = 42;
static int __attribute__((noinline)) target(void) { return 71; }

// Consecutive statements may share the compiler's hidden operand
// storage, but an asm nested inside an input has a separate lifetime.
#define INC(x,y) __asm__ volatile ("addl %1,%0" : "+r"(x) : "r"(y) : "cc")
#define FOUR(x,y) INC(x,y); INC(x,y); INC(x,y); INC(x,y)
#define SIXTEEN(x,y) FOUR(x,y); FOUR(x,y); FOUR(x,y); FOUR(x,y)
#define SIXTY_FOUR(x,y) SIXTEEN(x,y); SIXTEEN(x,y); SIXTEEN(x,y); SIXTEEN(x,y)

// Inline siblings may share storage. Nested calls must not overwrite
// arrays that are still live in their caller, including aligned arrays.
static __attribute__((always_inline)) inline int inner(int v)
{
    int buf[48] __attribute__((aligned(16)));
    buf[0] = v + 1;
    buf[47] = v - 1;
    __asm__ volatile ("" : : "r"(buf) : "memory");
    return buf[0] + buf[47] + ((unsigned long)buf & 15);
}

static __attribute__((always_inline)) inline int outer(int v)
{
    int buf[64];
    buf[0] = v;
    buf[47] = v + 2;
    __asm__ volatile ("" : : "r"(buf) : "memory");
    int ret = inner(v + 3);
    return buf[0] + buf[47] + ret;
}

static __attribute__((noinline)) int repeated_calls(int v)
{
    int total = 0;
#define GROUP() total += outer(v++); total += outer(v++); total += outer(v++); total += outer(v++)
    GROUP(); GROUP(); GROUP(); GROUP();
#undef GROUP
#ifdef __OPTIMIZE__
    void *sp;
    __asm__ volatile ("movq %%rsp,%0" : "=r"(sp));
    if ((unsigned long)__builtin_frame_address(0) - (unsigned long)sp > 2048)
        return -1;
#endif
    return total;
}

static __attribute__((noinline)) int repeated(int x, int y)
{
    SIXTY_FOUR(x,y);
    SIXTY_FOUR(x,y);
    INC(x, ({ int z = 3; INC(z, y); z; }));
    void *sp;
    __asm__ volatile ("movq %%rsp,%0" : "=r"(sp));
    if ((unsigned long)__builtin_frame_address(0) - (unsigned long)sp > 1024)
        return -1;
    return x;
}

static int flag(int value) {
    int set;
    __asm__ volatile ("cmpl $3,%1" : "=@ccg"(set) : "r"(value) : "cc");
    return set;
}

static int byte_flag(void) {
    _Bool b;
    __asm__ volatile ("movq $0x100, %q0; movb $0, %b0" : "=a"(b));
    return b;
}

static int dispatch(int x) {
    if (x < 0) return -1;
    __asm__ volatile ("addl %[k], %0" : "+r"(x) : [k]"i"(7) : "cc");
    __asm__ goto ("incl %0; cmpl $10,%0; je %l[ok]" : "+a"(x) : : "cc" : ok);
    return x;
ok:
    return 2*x;
}

#define CHECK_LOCAL(x) ({                                             \
    __label__ fail, done;                                             \
    int result = -1;                                                  \
    __asm__ goto ("test %0,%0; jz %l[fail]" : : "r"(x) : "cc" : fail); \
    result = 1;                                                       \
    goto done;                                                        \
fail:                                                                 \
    result = 0;                                                       \
done:                                                                 \
    result;                                                           \
})

static long constrained(long n) {
    register long fixed __asm__("r11") = n;
    __asm__ volatile ("addq %[other],%[src]"
                      : "+r"(fixed)
                      : [src]"r"(fixed), [other]"r"(n)
                      : "cc", "rax", "rcx", "rdx", "rsi", "rdi", "r8", "r9", "r10", "memory");
    __asm__ volatile ("addq %1,%0" : "+r"(fixed) : "er"(1UL << 63) : "cc");
    return fixed;
}

int main(void) {
    printf("%d %d %d\n", local_asm(39), repeated(5, 3), repeated_calls(1));
    printf("%d %d\n", CHECK_LOCAL(0), CHECK_LOCAL(8));
    long sum;
    __asm__("addq %[n],%[sum]" : [sum] "=r"(sum) : "[sum]"(37L), [n] "r"(5L) : "cc");
    printf("%ld\n", sum);
    unsigned char byte = 130;
    unsigned short word = 63;
#ifdef __clang__
    __asm__ volatile ("shrb %0; shrw %1; shrl %2" : "+m"(byte), "+m"(word), "+m"(number) : : "cc");
#else
    __asm__ volatile ("shr%z0 %0; shr%z1 %1; shr%z2 %2" : "+m"(byte), "+m"(word), "+m"(number) : : "cc");
#endif
    printf("%u %u %d\n", byte, word, number);
    int y, (*f)(void);
    __asm__ volatile ("movl %1,%0" : "=a"(y) : "m"(number));
    __asm__ volatile ("incl %0" : "+m"(number) : : "cc");
    const char *message;
    __asm__ volatile ("movq %1, %0" : "=r"(message) : "r"("abcdefghi"));
    printf("%s\n", message);
    __asm__ volatile ("leaq %c1(%%rip), %0" : "=r"(f) : "i"(target));
    __asm__ volatile ("leaq %c1(%%rip), %0" : "=r"(address) : "i"(&number));
    printf("%d %d %d %d %d %d\n", dispatch(1), dispatch(2), dispatch(-1), y, *address, f());
    printf("%d %d %d %lx\n", flag(3), flag(4), byte_flag(), (unsigned long)constrained(8));
}
#else
int main(void) { return 0; }
#endif
