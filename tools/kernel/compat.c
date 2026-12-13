// Freestanding i386 test for the kernel's compatibility layer and 32-bit vDSO.
typedef unsigned int u32;
typedef long long s64;

_Static_assert(sizeof(void *) == 4 && sizeof(long) == 4, "i386 ABI");

__asm__(".text\n.globl _start\n_start:\n"
        "movl %esp,%eax\n"
        "andl $-16,%esp\n"
        "subl $12,%esp\n"
        "pushl %eax\n"
        "call check_compat\n"
        "movl %eax,%ebx\n"
        "movl $1,%eax\n"
        "int $0x80\n"
        "ud2\n");

static int syscall3(int n, u32 a, u32 b, u32 c)
{
    int res;
    __asm__ volatile("int $0x80" : "=a"(res)
                     : "0"(n), "b"(a), "c"(b), "d"(c) : "memory", "cc");
    return res;
}

// The kernel maps the vDSO as an in-memory ELF shared object. Resolve the
// exported clock function from the program headers, without a libc loader.
static void *lookup(const unsigned char *base, const char *name)
{
    const u32 *header = (const u32 *)base;
    if (header[0] != 0x464c457f || base[4] != 1) return 0;
    const u32 *ph = (const u32 *)(base + header[7]);
    const u32 *dyn = 0;
    unsigned count = ((const unsigned short *)base)[22];
    for (unsigned i = 0; i < count; ++i, ph += 8)
        if (ph[0] == 2) dyn = (const u32 *)(base + ph[2]); // PT_DYNAMIC
    if (!dyn) return 0;
    const u32 *symbols = 0;
    const char *strings = 0;
    u32 n = 0;
    for (; dyn[0]; dyn += 2) {
        if (dyn[0] == 4) n = ((const u32 *)(base + dyn[1]))[1]; // DT_HASH
        if (dyn[0] == 5) strings = (const char *)(base + dyn[1]);
        if (dyn[0] == 6) symbols = (const u32 *)(base + dyn[1]);
    }
    if (!symbols || !strings) return 0;
    for (unsigned i = 0; i < n; ++i, symbols += 4) {
        const char *s = strings + symbols[0];
        unsigned j = 0;
        while (s[j] && s[j] == name[j]) ++j;
        if (!s[j] && !name[j]) return (void *)(base + symbols[1]);
    }
    return 0;
}

struct timespec64 { s64 sec, nsec; };
typedef int (*read_clock)(int, struct timespec64 *);

static int valid(const struct timespec64 *t)
{
    return t->sec >= 0 && t->nsec >= 0 && t->nsec < 1000000000;
}

static int ordered(const struct timespec64 *a, const struct timespec64 *b)
{
    return a->sec < b->sec || (a->sec == b->sec && a->nsec <= b->nsec);
}

int check_compat(const u32 *stack)
{
    if (syscall3(20, 0, 0, 0) <= 0) return 10; // getpid
    const u32 *aux = stack + *stack + 2;
    while (*aux) ++aux;
    ++aux;
    while (aux[0] && aux[0] != 33) aux += 2; // AT_SYSINFO_EHDR
    if (!aux[0]) return 11;
    read_clock gettime = lookup((const unsigned char *)aux[1], "__vdso_clock_gettime64");
    if (!gettime) return 12;
    struct timespec64 a, b, c;
    if (syscall3(403, 1, (u32)&a, 0)) return 13; // CLOCK_MONOTONIC
    if (gettime(1, &b)) return 14;
    if (syscall3(403, 1, (u32)&c, 0)) return 15;
    if (!valid(&a) || !valid(&b) || !valid(&c)) return 16;
    if (!ordered(&a, &b) || !ordered(&b, &c)) return 17;
    static const char msg[] = "STOGIR I386 CLOCK CHECK PASSED\n";
    int len = sizeof msg - 1;
    if (syscall3(4, 1, (u32)msg, len) != len) {
        // A modular serial driver can leave both /init and /compat
        // without stdout. Use the initramfs log device in that case.
        int fd = syscall3(5, (u32)"/dev/kmsg", 1, 0);
        if (fd < 0 || syscall3(4, fd, (u32)msg, len) != len) return 18;
        syscall3(6, fd, 0, 0);
    }
    return 0;
}
