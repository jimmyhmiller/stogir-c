#include <stdio.h>
#include <stdint.h>

#define TWICE(n) ((n) == (n))
_Static_assert(TWICE(__COUNTER__), "expand each argument " "only once");
#define STRUCT(name, ...) struct name { __VA_ARGS__ }
STRUCT(example, int first;
#if 1
       int second;
#endif
       int third;);

typedef unsigned int word __attribute__((mode(__word__)));
typedef int half __attribute__((__mode__(HI)));
enum small { A = -1, B = 100 } __attribute__((packed));
_Static_assert(sizeof(word) == 8 && sizeof(half) == 2 && sizeof(enum small) == 1, "layout");
_Static_assert(__builtin_bswap16(0xfff0) == 0xf0ff, "bswap");

static int history;
static void finish(int *p) { history = history * 10 + *p; }
static int f(int jump) {
    int a __attribute__((cleanup(finish))) = 1;
    {
        int b __attribute__((cleanup(finish))) = 2;
        if (jump) goto out;
        return history + b;
    }
out:
    return history + a;
}
#define V(x) ({ __label__ done; int v = (x); goto done; v++; done: v; })
int main(void) {
    int arr[] = { 3, 4 };
    __auto_type p = arr;
    __builtin_choose_expr(sizeof(long) == 8, p[1], (void)0) = 9;
    int i = 0;
    const __auto_type j = __builtin_choose_expr(1, p[i++], ++i);
    printf("%d %d %d %d %d\n", i, j, p[1], V(6), V(12));
    int r = f(0);
    printf("%d %d\n", r, history);
    history = 0;
    r = f(1);
    printf("%d %d\n", r, history);
    history = 0;
    for (int k = 0; k < 4; ++k) {
        int value __attribute__((cleanup(finish))) = k + 1;
        if (!k) continue;
        if (k == 2) break;
    }
    volatile unsigned long v = 1UL << 45;
    printf("%d %d %d %d\n", history, __builtin_ffsll(v), __builtin_ffs(0), __builtin_ffs(8));
}
