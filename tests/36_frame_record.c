#include <stdio.h>

#if defined(__x86_64__) && defined(__linux__)

__attribute__((noinline))
static int check(void *caller_frame, void *caller_pc)
{
    void *fp, *pc;
    __asm__ volatile("mov %%rbp,%0; mov 8(%%rbp),%1" : "=r"(fp), "=r"(pc));
    if (fp != __builtin_frame_address(0)) return 1;
    if (pc != __builtin_return_address(0)) return 2;
    if (caller_frame != __builtin_frame_address(1)) return 3;
    if (caller_pc != __builtin_return_address(1)) return 4;
    return pc == caller_pc ? 5 : 0;
}

__attribute__((noinline))
static int caller(void)
{
    void *f = __builtin_frame_address(0);
    void *r = __builtin_return_address(0);
    if (__builtin_extract_return_addr(__builtin_frob_return_addr(r)) != r)
        return 10;
    return check(f, r) + 11;
}

int main(void)
{
    printf("%d\n", caller());
    return 0;
}
#else
int main(void) { return 0; }
#endif
