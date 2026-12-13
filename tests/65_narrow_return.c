// The caller owns extension of the defined result bits. In particular,
// al can be zero while the rest of eax still holds a nonzero value.
#if defined(__linux__) && (defined(__x86_64__) || defined(__i386__))
#include <stdio.h>
extern _Bool zero(void);
extern _Bool valid(void);
extern int negative(void);
extern unsigned wrap(void);
__asm__(".text\nzero: mov $256,%eax; ret\nvalid: mov $257,%eax; ret\n"
        "negative: mov $-2,%eax; ret\nwrap: mov $-1,%eax; ret\n");
__attribute__((noinline)) int forward(void) { return negative(); }
__attribute__((noinline)) unsigned extend(void) { return wrap(); }
int main(void) {
  printf("%d %d %lld %llu\n", (int)zero(), (int)valid(), (long long)forward(), (unsigned long long)extend());
}
#else
int main(void) { return 0; }
#endif
