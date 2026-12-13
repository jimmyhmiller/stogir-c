#include <stdio.h>
#include <stdint.h>

/* A comparison proved in one arm may also be used outside it. */
static int __attribute__((noinline)) guarded(int n, int choice)
{
    int ge = n >= 0;
    int k = choice && __builtin_constant_p(n >= 0) ? n >= 0 : ge;
    if (n > 0) k += n >= 0;
    return k * 10 + ge;
}

static int __attribute__((noinline)) classify(unsigned code)
{
    switch (code) {
    case 0xfffffff0u: return (int)code == -16 ? 1 : 2;
    case 0x10003: return (unsigned short)code != 3 ? 3 : 4;
    case 0x80: return (signed char)code == -128 ? 5 : 6;
    case 12: return (int)code != 12 ? 7 : 8;
    default: return (int)code < 0;
    }
}

struct triple { unsigned a, b; int c; };
static struct triple __attribute__((noinline)) three(int n)
{
    struct triple t = {n * 17u, n ^ 99u, n};
    return t;
}

static void __attribute__((noinline)) test(int v)
{
    struct triple a = three(v), b = a;
    unsigned x = v, y = x * 42607u + 111;
    int min = (int)(x < y ? x : y);
    int max = (int)(x <= y ? y : x);
    printf("%d %d %d %d %d %u %u %d\n", guarded(v, v & 1), guarded(v, 1),
           classify(v), min, max, b.a, b.b, b.c);
}

int main(void)
{
    test(-16);
    test(0x10003);
    test(128);
    test(12);
    test(-128);
    test(0);
    test(1);
    test(INT32_MIN);
    test(INT32_MAX);
}
