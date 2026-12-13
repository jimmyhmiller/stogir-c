#include <stdio.h>

#if defined(__linux__)
static int n;
__attribute__((constructor(201))) static void after(void) { n = n * 10 + 2; }
__attribute__((constructor(101))) static void before(void) { n = 1; }
__attribute__((constructor)) static void last(void) { n = n * 10 + 3; }
__attribute__((destructor(201))) static void first_exit(void) { n++; }
__attribute__((destructor(101))) static void finish(void) { printf("exit %d\n", n); }
int main(void) { printf("main %d\n", n); return n != 123; }
#else
int main(void) { return 0; }
#endif
