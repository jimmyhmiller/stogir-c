static int calls;
static char data[8];

static char *end(int index)
{
    ++calls;
    return data + index;
}

static __attribute__((noinline))
int check_args(int a, int b, int c, int d, int e, int f, int g,
               unsigned char *p, int h)
{
    if ((__UINTPTR_TYPE__)p & 15) return 3;
    p[0] = a + b + c + d;
    p[28] = e + f + g + h;
    return p[0] != 10 || p[28] != 26;
}

__attribute__((noinline)) static int exercise(int bytes)
{
    void *start = __builtin_stack_save();
    unsigned sum = 0;
    for (int i = 0; i < 2048; ++i) {
        void *mark = __builtin_stack_save();
        volatile unsigned char *p = __builtin_alloca(bytes + (i & 3));
        p[0] = i;
        p[bytes - 1] = i >> 8;
        sum += p[0] + p[bytes - 1];
        __builtin_stack_restore(mark);
    }
    if (__builtin_stack_save() != start) return 1;
    if (sum != 2048 * 131) return 2;
    int n = bytes;
    unsigned char *p = __builtin_alloca_with_align_and_max(n++, 8 * 64, 16384);
    if (n != bytes + 1 || ((__UINTPTR_TYPE__)p & 63)) return 4;
    p[0] = 42;
    p[bytes - 1] = 81;
    unsigned char *q = __builtin_alloca_with_align(n, 2048);
    if ((__UINTPTR_TYPE__)q & 255) return 5;
    // Three arguments go on the x86-64 stack. A dynamic allocation
    // above this area still needs its full 16-byte alignment.
    if (check_args(1, 2, 3, 4, 5, 6, 7, __builtin_alloca_with_align(n, 128), 8))
        return 7;
    if (p[0] != 42 || p[bytes - 1] != 81) return 6;
    __builtin___clear_cache(end(0), end(8));
    return calls != 2;
}

int main(void)
{
    return exercise(8192);
}
