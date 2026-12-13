// Compiled with patchable entries before and after the symbol, return
// signing, BTI and stack guards. Inspect the actual linked entry records.
#include <stdint.h>

extern const uint32_t *__start___patchable_function_entries[];
extern const uint32_t *__stop___patchable_function_entries[];

#if __ARM_FEATURE_BTI_DEFAULT != 1 || !__ARM_FEATURE_PAC_DEFAULT
#error "missing branch-protection predefines"
#endif

static __attribute__((noinline)) void *caller(void)
{
    return __builtin_return_address(0);
}

__attribute__((noinline))
int guarded(int n)
{
    volatile char buf[32];
    buf[n & 31] = 9;
    void *pc = caller();
    if ((uintptr_t)pc - (uintptr_t)guarded >= 512) return -1;
    return buf[n & 31] + 1;
}

__attribute__((patchable_function_entry(0)))
int main(void)
{
    unsigned seen = 0;
    for (const uint32_t **e = __start___patchable_function_entries;
         e < __stop___patchable_function_entries; ++e) {
        const uint32_t *p = *e;
        if (p + 2 == (const uint32_t *)guarded) seen |= 1;
        else if (p + 2 == (const uint32_t *)caller) seen |= 2;
        else return 1;
        if (p[0] != 0xd503201f || p[1] != 0xd503201f ||
            p[2] != 0xd503245f || p[3] != 0xd503201f || p[4] != 0xd503201f) return 2;
    }
    if (seen != 3) return 3;
    return guarded(14) != 10;
}
