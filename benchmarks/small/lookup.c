typedef struct { const unsigned long *base, *top, *nil; } Frame;
unsigned long run(const Frame *, int);

#ifndef DRIVER
unsigned long run(const Frame *f, int i) {
#ifdef SPLIT
    if (i > 0) {
        const unsigned long *p = f->base + i;
        return *(p >= f->top ? f->nil : p);
    }
    if (i > -1000000) return f->top[i];
    return *f->nil;
#else
    const unsigned long *p;
    if (i > 0) {
        p = f->base + i;
        if (p >= f->top) p = f->nil;
    } else if (i > -1000000) {
        p = f->top + i;
    } else {
        p = f->nil;
    }
    return *p;
#endif
}
#else
#include <stdio.h>

int main(void) {
    unsigned long a[65];
    for (unsigned i = 0; i < 65; ++i) a[i] = (i * 43u) % 65u;
    Frame f = {a, a + 64, a + 64};
    if (run(&f, 3) != a[3] || run(&f, 64) != a[64] ||
        run(&f, -1000000) != a[64] || run(&f, -1) != a[63]) return 1;
    unsigned long sum = 0;
    for (int i = 0; i < 24000000; ++i) sum += run(&f, -1 - (i & 63));
    printf("%lu\n", sum);
}
#endif
