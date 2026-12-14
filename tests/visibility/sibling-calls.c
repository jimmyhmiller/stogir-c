extern long side(void *);
extern long read_local(void);
extern int *published;
extern double measure(void *);
extern long var(int, ...);
extern long sum(long, long, long, long, long, long, long, long, long);

#ifdef DRIVER
#include <stdarg.h>

int *published;
static int total;

long side(void *p) { return total += *(int *)p; }
double measure(void *p) { return side(p) + 0.5; }

long var(int n, ...) {
    va_list ap;
    va_start(ap, n);
    total += n + va_arg(ap, int);
    va_end(ap);
    return total;
}

long sum(long a, long b, long c, long d, long e, long f, long g, long h, long i) {
    return total += a + b + c + d + e + f + g + h + i;
}

long read_local(void) {
    volatile int scratch[32];
    for (int i = 0; i < 32; ++i) scratch[i] = i + 700;
    return side(published);
}

void discarded(void *);
void floating(void *);
void variadic(int);
void stack_args(long);
void indirect(long (*)(void *), void *);
long returned(void *);
void local(int);
void publish(int);
long publish_return(int);
unsigned long count(unsigned long);
unsigned long gcd(unsigned long, unsigned long);
void barrier(void);

int main(void) {
    int n = 3;
    discarded(&n);
    indirect(side, &n);
    if (returned(&n) != 9) return 1;
    local(5);
    if (total != 14) return 2;
    publish(20);
    if (total != 34 || publish_return(21) != 55) return 3;
    floating(&n);
    variadic(2);
    stack_args(9);
    if (total != 109) return 4;
    barrier();
    return count(10) != 55 || gcd(30, 21) != 3;
}
#else
void discarded(void *p) { (void)side(p); }
void floating(void *p) { (void)measure(p); }
void variadic(int n) { var(n, 4); }
void stack_args(long n) { sum(1, 2, 3, 4, 5, 6, 7, 8, n); }
void indirect(long (*fn)(void *), void *p) { fn(p); }
long returned(void *p) { return side(p); }
void local(int n) { side(&n); }

// A callee with no arguments can still reach a live stack slot.
void publish(int n) { published = &n; read_local(); }
long publish_return(int n) { published = &n; return read_local(); }

__attribute__((noinline)) unsigned long count(unsigned long n) {
    if (!n) return 0;
    return n + count(n - 1);
}

__attribute__((noinline)) unsigned long gcd(unsigned long a, unsigned long b) {
    if (!b) return a;
    return gcd(b, a % b);
}

// The assembler needs a real call site for the placeholder.
void barrier(void) { __asm__ volatile("nop" ::: "memory"); }
#endif
