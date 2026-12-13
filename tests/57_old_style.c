#include <stdio.h>
#include <stdarg.h>

struct empty { unsigned char a[0]; };
static int count;

static struct empty make(void)
{
    struct empty e = {};
    count++;
    return e;
}

static int take(struct empty e, int value, ...)
{
    va_list ap;
    va_start(ap, value);
    struct empty more = va_arg(ap, struct empty);
    int extra = va_arg(ap, int);
    va_end(ap);
    return value + extra;
}

static __attribute__((noinline)) int legacy(a, b, c, d)
    float a;
    unsigned char b;
    short c;
    double d;
{
    float *f = &a;
    return sizeof(a) + sizeof(b) + sizeof(c) + (int)(*f * d) + b + c;
}

static int first(n, a)
    int n;
    int a[n];
{
    return a[0];
}

int main(void)
{
    int values[1] = {17};
    if (first(1, values) != 17) return 1;
    int (*fp)() = legacy;
    struct empty e = make();
    int x = take(make(), 3, make(), 81);
    int a = fp(2.5f, (unsigned char)224, (short)-20, 10.5);
    int b = legacy(4.5f, (unsigned char)128, (short)-31, 4.);
    printf("%d %d %d %d\n", count, x, a, b);
}
