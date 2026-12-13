#define _GNU_SOURCE
#if defined(__x86_64__) && defined(__linux__)
#include <sys/mman.h>
#include <sys/wait.h>
#include <stdio.h>
#include <unistd.h>

struct shared {
    unsigned long value;
    unsigned version;
};

/* A writer in another process publishes a new version through shared
   memory. Neither read may be moved out of the retry loop. */
static unsigned long __attribute__((noinline)) snapshot(struct shared *p)
{
    unsigned start;
    unsigned long value;
    do {
        start = p->version;
        __asm__ __volatile__("" ::: "memory");
        value = p->value;
        __asm__ __volatile__("" ::: "memory");
    } while ((start & 1) || start != p->version);
    return value;
}

int main(void)
{
    struct shared *p = mmap(0, sizeof(*p), PROT_READ | PROT_WRITE,
                            MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    if (p == MAP_FAILED) return 1;
    p->version = 1;
    pid_t child = fork();
    if (child < 0) return 2;
    if (!child) {
        usleep(25000);
        p->value = 12345678;
        __asm__ __volatile__("" ::: "memory");
        p->version = 2;
        _exit(0);
    }
    alarm(5);
    unsigned long result = snapshot(p);
    alarm(0);
    int status = -1;
    if (waitpid(child, &status, 0) != child || status) return 3;
    printf("%lu\n", result);
    return result != 12345678;
}
#else
int main(void) { return 0; }
#endif
