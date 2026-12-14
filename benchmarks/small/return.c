// Compile the driver separately so the caller and step stay identical.
unsigned step(unsigned);
unsigned run(unsigned);

#ifndef DRIVER
unsigned run(unsigned x) {
#if defined(DIRECT)
    return step(x);
#elif defined(INIT)
    unsigned r = step(x);
    return r;
#else
    unsigned r;
    r = step(x);
    return r;
#endif
}
#else
#include <stdio.h>

unsigned step(unsigned x) { return x * 33u + 7u; }

int main(void) {
    unsigned x = 5;
    for (unsigned i = 0; i < 24000000; ++i) x = run(x);
    printf("%u\n", x);
}
#endif
