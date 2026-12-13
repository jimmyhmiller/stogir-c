// Standalone Linux init. No C library, dynamic loader or target SDK.
#ifdef __aarch64__
__asm__(".text\n.globl _start\n_start:\n"
        "mov x29, xzr\n"
        "bl init_main\n"
        "brk #0\n"
        ".globl syscall5\nsyscall5:\n"
        "mov x8, x0\n"
        "mov x0, x1\n"
        "mov x1, x2\n"
        "mov x2, x3\n"
        "mov x3, x4\n"
        "mov x4, x5\n"
        "svc #0\n"
        "ret\n");
extern long syscall5(long n, long a, long b, long c, long d, long e);
enum {
    SYS_openat = 56, SYS_close = 57, SYS_read = 63, SYS_write = 64,
    SYS_exit = 93, SYS_pause = 73, /* ppoll with no fds */
    SYS_delete_module = 106, SYS_reboot = 142, SYS_getpid = 172,
    SYS_clone = 220, SYS_wait4 = 260, SYS_finit_module = 273,
    SYS_open = -1, SYS_fork = -2
};
static long syscall3(long n, long a, long b, long c)
{
    if (n == SYS_open) return syscall5(SYS_openat, -100, a, b, c, 0);
    if (n == SYS_fork) return syscall5(SYS_clone, 17, 0, 0, 0, 0);
    return syscall5(n, a, b, c, 0, 0);
}
#else
__asm__(".text\n.globl _start\n_start:\n"
        "xorl %ebp,%ebp\n"
        "call init_main\n"
        "ud2\n");

#ifdef __i386__
enum {
    SYS_exit = 1, SYS_fork = 2, SYS_read = 3, SYS_write = 4, SYS_open = 5,
    SYS_close = 6, SYS_execve = 11, SYS_getpid = 20, SYS_pause = 29,
    SYS_reboot = 88, SYS_wait4 = 114, SYS_delete_module = 129, SYS_finit_module = 350
};
#else
enum {
    SYS_read = 0, SYS_write = 1, SYS_open = 2, SYS_close = 3, SYS_pause = 34,
    SYS_getpid = 39, SYS_fork = 57, SYS_execve = 59, SYS_exit = 60, SYS_wait4 = 61,
    SYS_reboot = 169, SYS_delete_module = 176, SYS_finit_module = 313
};
#endif

static long syscall3(long n, long a, long b, long c)
{
    long res;
    // All calls here use a zero or unused fourth parameter.
#ifdef __i386__
    __asm__ volatile("int $0x80" : "=a"(res)
                     : "0"(n), "b"(a), "c"(b), "d"(c), "S"(0)
                     : "cc", "memory");
#else
    __asm__ volatile("xor %%r10d, %%r10d\n\tsyscall"
                     : "=a"(res)
                     : "a"(n), "D"(a), "S"(b), "d"(c)
                     : "rcx", "r10", "r11", "cc", "memory");
#endif
    return res;
}
#endif

static void report(const char *msg, long count)
{
    if (syscall3(SYS_write, 1, (long)msg, count) == count) return;
    // A modular serial driver leaves PID 1 without standard output.
    // /dev/kmsg reaches the same early console as the kernel log.
    long fd = syscall3(SYS_open, (long)"/dev/kmsg", 1, 0);
    if (fd >= 0) {
        syscall3(SYS_write, fd, (long)msg, count);
        syscall3(SYS_close, fd, 0, 0);
    }
}

static int fib(int n)
{
    return n < 2 ? n : fib(n - 1) + fib(n - 2);
}

#ifdef MODULE_NAME
static int module_error(const char *name, long error)
{
    static const char hex[] = "0123456789abcdef";
    char msg[] = " errno 0x0000\n";
    long n = 0;
    while (name[n]) n++;
    report(name, n);
    for (int i = 0; i < 4; i++)
        msg[12 - i] = hex[((-error) >> (4 * i)) & 15];
    report(msg, sizeof msg - 1);
    return 0;
}
#endif

static int check(void)
{
    if (syscall3(SYS_getpid, 0, 0, 0) != 1) return 0;
#ifdef MODULE_NAME
#ifdef IMA_BYTES
    // newc carries file contents only. Restore the IMA signature before
    // the guest loads the module from its pinned filesystem.
    static unsigned char signature[IMA_BYTES];
    long sigfd = syscall3(SYS_open, (long)"/probe.sig", 0, 0);
    if (sigfd < 0) return module_error("open signature", sigfd);
    long bytes = syscall3(SYS_read, sigfd, (long)signature, IMA_BYTES);
    syscall3(SYS_close, sigfd, 0, 0);
    if (bytes != IMA_BYTES) return module_error("read signature", bytes);
    long set;
#ifdef __aarch64__
    set = syscall5(5, (long)"/probe.ko", (long)"security.ima", (long)signature, IMA_BYTES, 0);
#elif defined(__i386__)
    __asm__ volatile("int $0x80" : "=a"(set)
                     : "0"(226), "b"((long)"/probe.ko"), "c"((long)"security.ima"),
                       "d"((long)signature), "S"(IMA_BYTES), "D"(0)
                     : "cc", "memory");
#else
    register long size __asm__("r10") = IMA_BYTES;
    register long flags __asm__("r8") = 0;
    __asm__ volatile("syscall" : "=a"(set)
                     : "a"(188L), "D"((long)"/probe.ko"), "S"((long)"security.ima"),
                       "d"((long)signature), "r"(size), "r"(flags)
                     : "rcx", "r11", "cc", "memory");
#endif
    if (set != 0) return module_error("setxattr", set);
#endif
    long fd = syscall3(SYS_open, (long)"/probe.ko", 0, 0);
    if (fd < 0) return module_error("open", fd);
    long loaded = syscall3(SYS_finit_module, fd, (long)"", 0);
    syscall3(SYS_close, fd, 0, 0);
    if (loaded != 0) return module_error("init_module", loaded);
    long removed = syscall3(SYS_delete_module, (long)MODULE_NAME, 0, 0);
    if (removed != 0) return module_error("delete_module", removed);
    static const char msg[] = "STOGIR MODULE CHECK PASSED " MODULE_NAME "\n";
    report(msg, sizeof msg - 1);
#endif
    volatile int n = 12;
    long pid = syscall3(SYS_fork, 0, 0, 0);
    if (pid < 0) return 0;
    if (!pid) {
        syscall3(SYS_exit, fib(n), 0, 0);
        __builtin_unreachable();
    }
    int status = -1;
    long waited = syscall3(SYS_wait4, pid, (long)&status, 0);
    if (waited != pid || status != (144 << 8)) return 0;
#ifdef CHECK_I386
    pid = syscall3(SYS_fork, 0, 0, 0);
    if (pid < 0) return 0;
    if (!pid) {
        const char *args[] = { "/compat", 0 };
        syscall3(SYS_execve, (long)args[0], (long)args, 0);
        syscall3(SYS_exit, 127, 0, 0);
        __builtin_unreachable();
    }
    waited = syscall3(SYS_wait4, pid, (long)&status, 0);
    if (waited != pid || status) {
        static const char hex[] = "0123456789abcdef";
        char msg[] = "compat status 0x0000\n";
        for (int i = 0; i < 4; i++)
            msg[19 - i] = hex[(status >> (4 * i)) & 15];
        report(msg, sizeof msg - 1);
        return 0;
    }
#endif
    return 1;
}

void init_main(void)
{
    static const char ok[] = "STOGIR LINUX BOOTED INTO USERSPACE\n";
    static const char bad[] = "STOGIR USERSPACE CHECK FAILED\n";
    int passed = check();
    if (passed)
        report(ok, sizeof ok - 1);
    else
        report(bad, sizeof bad - 1);
    syscall3(SYS_reboot, 0xfee1dead, 672274793, 0x1234567);
    for (;;) syscall3(SYS_pause, 0, 0, 0);
}
