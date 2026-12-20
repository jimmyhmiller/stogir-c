#include <errno.h>
#include <stdio.h>
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>

typedef unsigned (*op)(unsigned, unsigned);
static unsigned plus(unsigned x, unsigned y) { return x + y; }
static unsigned times(unsigned x, unsigned y) { return x * y; }
static unsigned other(unsigned x, unsigned y) { return x ^ y; }
static op volatile funcs[] = {plus, times, other};

__attribute__((noinline)) unsigned apply(op f, unsigned x, unsigned y) { return f(x, y); }
unsigned choose(unsigned i, unsigned j) { return (i & 3) ? i + j * 8u : j + i * 2u; }
static void *work(void *arg) {
    unsigned x = 0;
    errno = 55;
    for (unsigned i = 0; i < 30000; i++) {
        op f = funcs[arg ? 2 : (i % 4 == 3)];
        x += apply(f, i, 7);
        x += choose(i, x);
    }
    if (errno != 55) abort();
    return (void *)(uintptr_t)x;
}

int main(int argc, char **argv) {
    pthread_t threads[4];
    for (int i = 0; i < 4; i++)
        if (pthread_create(&threads[i], NULL, work, argc > 1 ? argv : NULL)) return 1;
    for (int i = 0; i < 4; i++) {
        void *result;
        if (pthread_join(threads[i], &result)) return 2;
        printf("%u\n", (unsigned)(uintptr_t)result);
    }
    return 0;
}
