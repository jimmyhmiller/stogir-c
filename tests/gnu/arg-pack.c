#include <stdarg.h>

struct pair { long a, b; };

static __attribute__((noinline)) int use(int n, ...) {
    va_list args;
    va_start(args, n);
    int sum = 0;
    if (n > 0) sum += va_arg(args, int);
    if (n > 1) sum += (int)va_arg(args, double);
    if (n > 2) {
        struct pair p = va_arg(args, struct pair);
        sum += p.a + p.b;
    }
    va_end(args);
    return sum;
}

static inline __attribute__((always_inline)) int twice(int skip, ...) {
    int n = __builtin_va_arg_pack_len();
    if (skip) return n;
    return use(n, __builtin_va_arg_pack()) + use(n, __builtin_va_arg_pack());
}

static inline __attribute__((always_inline)) int again(int flag, ...) {
    return twice(flag, __builtin_va_arg_pack());
}

int main(void) {
    int count = 0;
    struct pair v = { 7, 8 };
    if (twice(0) != 0 || twice(0, (short)3) != 6) return 1;
    if (twice(0, ++count, 4.0f) != 10 || count != 1) return 2;
    if (twice(1, ++count, 3.0, v) != 3 || count != 2) return 3;
    if (again(0, ++count, 3.0, v) != 42 || count != 3) return 4;
    return 0;
}
