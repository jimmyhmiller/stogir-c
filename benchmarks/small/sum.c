typedef unsigned long U;
U run(const unsigned *p, U n);
#ifndef DRIVER
U run(const unsigned *p, U n) {
    U s = 0;
#ifdef COUNTDOWN
    while (n--) s += *p++;
#elif defined(LIMIT)
    const unsigned *end = p + n;
    while (p < end) s += *p++;
#else
    for (U i = 0; i < n; ++i) s += p[i];
#endif
    return s;
}
#else
#include <stdio.h>
int main(void) {
    unsigned data[1032];
    for (unsigned i = 0; i < 1032; ++i) data[i] = i * 2654435761u;
    U s = 0;
    for (unsigned i = 0; i < 50000; ++i) s += run(data + (i & 7), 1024 - (i & 31));
    printf("%lu\n", s);
}
#endif
