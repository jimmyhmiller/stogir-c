// Exercise both directions of the i386 vector ABI, including register
// exhaustion, an indirect call, a hidden result and a variadic argument.
typedef unsigned char b4 __attribute__((vector_size(4)));
typedef unsigned u2 __attribute__((vector_size(8)));
typedef int i4 __attribute__((vector_size(16)));
typedef int i8 __attribute__((vector_size(32)));

b4 small(int, b4, int);
u2 pair(u2, int, u2, u2, int, u2);
i4 lanes(int, i4, i4, int, i4, i4, i4);
i4 mix(u2, i4, u2, i4);
i8 wide(int, i8, i4, int);
i4 var(int, ...);

#ifdef PROVIDER
b4 small(int a, b4 v, int b)
{
    v[0] = a;
    v[3] += b;
    return v;
}
u2 pair(u2 a, int p, u2 b, u2 c, int q, u2 d)
{
    return (a ^ b) + (c - d) + (u2){p,q};
}
i4 lanes(int a, i4 x, i4 y, int b, i4 z, i4 p, i4 q)
{
    return (x + y) * z - p + q + (i4){a, b, 0, 0};
}
i4 mix(u2 a, i4 b, u2 c, i4 d)
{
    return b - d + (i4){a[0], a[1], c[0], c[1]};
}
i8 wide(int n, i8 x, i4 y, int m)
{
    x[0] += n;
    x[3] -= y[1];
    x[7] += m;
    return x;
}
i4 var(int k, ...)
{
    __builtin_va_list ap;
    __builtin_va_start(ap, k);
    int x = __builtin_va_arg(ap, int);
    i4 y = __builtin_va_arg(ap, i4);
    int z = __builtin_va_arg(ap, int);
    __builtin_va_end(ap);
    return y + (i4){k, x, 0, z};
}
#else
__asm__(".text\n.globl _start\n_start:\ncall check\nmov %eax,%ebx\nmov $1,%eax\nint $0x80\nud2");

int check(void)
{
    b4 s = small(9, (b4){1,2,3,4}, 22);
    if (s[0] != 9 || s[1] != 2 || s[3] != 26) return 1;
    u2 t = pair((u2){4,3}, 5, (u2){5,1}, (u2){32,77}, 6, (u2){11,22});
    if (t[0] != 27 || t[1] != 63) return 2;
    i4 (*volatile call)(int, i4, i4, int, i4, i4, i4) = lanes;
    i4 r = call(4, (i4){1,2,3,4}, (i4){3,7,9,2}, 8, (i4){2,3,4,5},
                (i4){7,8,9,10}, (i4){11,12,13,14});
    if (r[0] != 16 || r[1] != 39 || r[2] != 52 || r[3] != 34) return 3;
    i8 w = wide(70, (i8){1,2,3,4,5,6,7,8}, r, -11);
    if (w[0] != 71 || w[3] != -35 || w[6] != 7 || w[7] != -3) return 4;
    i4 v = var(5, 6, r, 7);
    if (v[0] != 21 || v[1] != 45 || v[2] != 52 || v[3] != 41) return 5;
    i4 f = mix((u2){2,8}, (i4){3,1,2,7}, (u2){9,3}, (i4){1,5,3,2});
#ifdef __MMX__
    __asm__ volatile("emms");
#endif
    if (f[0] != 4 || f[1] != 4 || f[2] != 8 || f[3] != 8) return 6;
    return 0;
}
#endif
