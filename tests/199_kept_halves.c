// __fp16 is only a way to keep a number: it is a float wherever it is computed with, and a double
// where a function without a prototype for it is given it. _Float16 is a type to compute in.
#include <stdio.h>

typedef struct { __fp16 a, b; } kept;
static __fp16 large = 60000, small = 0.1f;

#define NAME(x) _Generic((x), __fp16: "__fp16", _Float16: "_Float16", float: "float", double: "double", default: "other")

int main(void)
{
    kept k = { 300, 400 };
    _Float16 h = 2;
    __fp16 *p = &k.a;
    printf("%d %d %d\n", (int)sizeof(__fp16), (int)sizeof(k.a * k.b), (int)sizeof(h * h));
    printf("%s %s %s %s %s\n", NAME(k.a * k.b), NAME(-k.a), NAME(+k.a), NAME(k.a + h), NAME(k.a + 1));
    printf("%s %s %s\n", NAME(k.a * 1.0), NAME(h + h), NAME(k.a < k.b ? k.a : k.b));
    printf("%s %s\n", NAME(*p), NAME(&k == 0));
    printf("%.6f %.6f\n", large * 2, k.a * k.b);
    printf("%.9f %.9f\n", small + small + small, -small);
    printf("%.6f %.6f\n", *p, large);
    k.a *= 100;
    k.b += 0.3f;
    k.b++;
    printf("%.6f %.6f %d %d\n", k.a, k.b, k.a > k.b, !small);
    return 0;
}
