#include <stdio.h>
typedef unsigned v4 __attribute__((vector_size(16)));
typedef float __attribute__((vector_size(16))) vf;
typedef int __attribute__((__vector_size__(16))) masks;

_Static_assert(sizeof(v4) == 16 && _Alignof(v4) == 16, "vector layout");
__attribute__((noinline)) v4 add(v4 a, v4 b) {
    return (a + b) ^ (v4){1, 2, 3, 4};
}
__attribute__((noinline)) vf madd(vf x, vf y) { return x * y + 2.0f; }
__attribute__((noinline)) masks cmp(v4 x, v4 y) { return x > y; }

int main(void) {
    v4 a = {1, 2, 3, 4}, b = {5, 6, 7, 8};
    v4 z = add(a, b);
    vf x = {1, 2, 3, 4}, y = {2, 3, 4, 5};
    vf r = madd(x, y);
    b[2] = 1;
    masks m = cmp(a, b);
    for (int i = 0; i < 4; ++i)
        printf("%u %.1f %d\n", z[i], (double)r[i], m[i]);
    return 0;
}
