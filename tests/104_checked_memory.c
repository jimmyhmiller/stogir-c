extern int printf(const char *, ...);

#define KEEP static __attribute__((noinline))

KEEP unsigned edit(unsigned char *p, const unsigned char *q, int c)
{
    void *a = __builtin___memcpy_chk(p, q, 13, 41);
    void *b = __builtin___memmove_chk(p + 3, p, 11, 38);
    void *d = __builtin___memset_chk(p + 14, c, 27, 27);
    return (a == p) + 2 * (b == p + 3) + 4 * (d == p + 14);
}

KEEP void move_dynamic(unsigned char *p, unsigned n, unsigned bound)
{
    __builtin___memmove_chk(p, p + 1, n, bound);
}

int main(void)
{
    unsigned char p[43], q[43];
    unsigned sum = 0;
    for (int c = -513; c < 517; ++c) {
        for (int j = 0; j < 43; ++j) {
            p[j] = (unsigned char)(c + j);
            q[j] = (unsigned char)(sum ^ j);
        }
        sum = sum * 31 + edit(p + 1, q, c);
        move_dynamic(p, sum % 42, 42);
        for (int j = 0; j < 43; ++j) sum = sum * 131 + p[j];
    }
    printf("%u\n", sum);
}
