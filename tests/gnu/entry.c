// Entry padding can straddle the function symbol. The link-order section
// records the start of each patch site, including per-function overrides.
extern unsigned char *__start___patchable_function_entries[];
extern unsigned char *__stop___patchable_function_entries[];

#if __CET__ & 1
#define LANDING_SIZE 4
#else
#define LANDING_SIZE 0
#endif

__attribute__((noinline))
int padded(int x) { return x + 2; }

int before(int) __attribute__((patchable_function_entry(7, 7), noinline));
int before(int x) { return x + 5; }

__attribute__((patchable_function_entry(4), noinline))
int after(int x) { return x * 2; }

__attribute__((patchable_function_entry(0), nocf_check))
int main(void)
{
#if __CET__ & 1
    unsigned char *code = (unsigned char *)padded;
    if (code[0] != 0xf3 || code[1] != 0x0f || code[2] != 0x1e) return 4;
    if (code[3] != (sizeof(void *) == 8 ? 0xfa : 0xfb)) return 5;
    if (*(unsigned char *)main == 0xf3) return 6;
#endif
    unsigned seen = 0;
    unsigned char **entry = __start___patchable_function_entries;
    for (; entry != __stop___patchable_function_entries; ++entry) {
        unsigned char *p = *entry;
        unsigned bytes;
        if (p + 3 == (unsigned char *)padded) {
            seen |= 1;
            bytes = 5;
        } else if (p + 7 == (unsigned char *)before) {
            seen |= 2;
            bytes = 7;
        } else if (p == (unsigned char *)after + LANDING_SIZE) {
            seen |= 4;
            bytes = 4;
        } else {
            return 1;
        }
        for (unsigned i = 0; i < bytes; ++i) {
            unsigned skip = bytes == 5 && i >= 3 ? LANDING_SIZE : 0;
            if (p[i + skip] != 0x90) return 2;
        }
    }
    if (seen != 7) return 3;
    return padded(2) + before(3) + after(5) != 22;
}
