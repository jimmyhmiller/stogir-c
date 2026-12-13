typedef int v4 __attribute__((vector_size(16)));
typedef unsigned u4 __attribute__((vector_size(16)));
typedef short s4 __attribute__((vector_size(8)));
typedef double d4 __attribute__((vector_size(32)));
typedef int v2 __attribute__((vector_size(8)));
static int calls;

static v4 input(int base)
{
    ++calls;
    return (v4){base, base + 1, base + 2, base + 3};
}

int main(void)
{
    v4 a = __builtin_shuffle(input(10), input(20), (u4){7, 2, 8, 29});
    if (calls != 2 || a[0] != 23 || a[1] != 12 || a[2] != 10 || a[3] != 21)
        return 1;
    v4 b = __builtin_shuffle(a, input(-2));
    if (calls != 3 || b[0] != 10 || b[1] != 21 || b[2] != 23 || b[3] != 12)
        return 2;
    v2 c = __builtin_shufflevector(input(30), a, 5, 3);
    if (calls != 4 || c[0] != 12 || c[1] != 33) return 3;
    s4 d = __builtin_convertvector(input(-3), s4);
    d4 e = __builtin_convertvector(d, d4);
    if (calls != 5 || e[0] != -3.0 || e[1] != -2.0 || e[2] != -1.0 || e[3] != 0.0)
        return 4;
    e[1] = 7.75;
    v4 f = __builtin_convertvector(e, v4);
    if (f[0] != -3 || f[1] != 7 || f[2] != -1 || f[3] != 0) return 5;
    return 0;
}
