// Runtime bounds can refer to parameters whose types were themselves
// established by evaluating an earlier bound.
static int row_size(int n, int matrix[n][n], char (*row)[sizeof *matrix]) {
    return sizeof *row;
}

static int literal(int n) {
    int calls = 0;
    int data[2][n];
    int (**ptr)[n] = &(int (*)[n + calls++]){data};
    if (calls != 1 || *ptr != data) return 1;
    if (--(__typeof__(++calls, data + 1)){data + 1} != data) return 2;
    if (calls != 2 || ++(int){41} != 42) return 3;
    (void)sizeof (int (*)[n + calls++]){data};
    return calls != 2;
}

// Escape two nested VLA scopes via fallthrough, break or goto. A later
// allocation must never overlap the earlier, still-live alloca.
__attribute__((noinline))
static int keep(int n, int how) {
    volatile unsigned char *p;
    do {
        volatile char first[n];
        first[0] = 1;
        {
            volatile char second[n + 1];
            second[0] = 2;
            p = __builtin_alloca(n);
            p[0] = first[0];
            p[n - 1] = second[0];
            if (how == 1) break;
            if (how == 2) goto out;
        }
    } while (0);
out:
    {
        volatile unsigned char *q = __builtin_alloca(4 * n + 64);
        for (int i = 0; i < 4 * n + 64; ++i) q[i] = 0;
    }
    return p[0] != 1 || p[n - 1] != 2;
}

int main(int argc, char **argv) {
    int n = argc + 31;
    int matrix[n][n];
    char bytes[sizeof *matrix];
    if (row_size(n, matrix, &bytes) != sizeof bytes) return 1;
    if (literal(n)) return 2;
    for (int how = 0; how < 3; ++how)
        if (keep(n, how)) return 3 + how;
    return 0;
}
