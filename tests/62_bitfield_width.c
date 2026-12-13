// clang-wrong: use GCC's extended integer precision for fields wider than int
#include <stdio.h>

static volatile struct {
    unsigned long long a:33;
    unsigned long long b:40;
    signed long long c:47;
    unsigned long long d:63;
} values = {0x1ffffffffULL, 0x8123456789ULL, -3, 0x7fffffffffffffffULL};

#define SHOW(x) printf("%llx\n", (unsigned long long)(x))

int main(void) {
    SHOW(values.a + 2);
    SHOW(values.a + 2ULL);
    SHOW(~values.b);
    SHOW(values.b << 8);
    SHOW((values.b << 8) >> 8);
    SHOW(values.a + values.b);
    SHOW(values.c - values.b);
    SHOW((0, values.d) + 1);
    SHOW(-values.a);
    SHOW((values.c ? values.b : 1) * 3);
    SHOW(values.a += 2);
    SHOW(values.d++);
    SHOW(values.d);
    return 0;
}
