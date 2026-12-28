// An empty asm is still a read and an opaque definition. Keep both
// halves live through it, including where a following asm names them.
#include <stdio.h>

typedef unsigned long long V __attribute__((vector_size(WIDTH)));
#define N (WIDTH / sizeof(unsigned long long))

static __attribute__((noinline)) void advance(V *p) {
    V a = p[0], b = p[1], c = p[2], d = p[3], e = p[4], f = p[5];
    __asm__("" : "+x"(a), "+x"(b), "+x"(c), "+x"(d), "+x"(e), "+x"(f));
    p[0] = a + f;
    p[1] = b ^ e;
    p[2] = c | d;
    p[3] = a & d;
    p[4] = b - c;
    p[5] = f ^ e;
}

static __attribute__((noinline)) void real_instruction(V *p) {
    V a = p[0], b = p[1];
#if WIDTH == 64
    __asm__("vpaddq %1, %0, %0" : "+v"(a) : "v"(b) : "zmm0");
#elif defined(__AVX2__)
    __asm__("vpaddq %1, %0, %0" : "+x"(a) : "x"(b) : "ymm0");
#else
    __asm__("vxorps %1, %0, %0" : "+x"(a) : "x"(b) : "ymm0");
#endif
    p[0] = a;
}

int main(void) {
    static V v[6];
    for (int i = 0; i < 6; ++i)
        for (int j = 0; j < N; ++j)
            v[i][j] = 0xff00123456789abcULL * (i + 7 * j + 1);
    for (int k = 0; k < 3; ++k) {
        advance(v);
        real_instruction(v);
        for (int i = 0; i < 6; ++i)
            for (int j = 0; j < N; ++j)
                printf("%016llx\n", v[i][j]);
    }
    return 0;
}
