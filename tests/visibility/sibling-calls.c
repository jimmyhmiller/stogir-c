extern long side(void *);
extern long read_local(void);
extern int *published;
extern double measure(void *);
extern long var(int, ...);
extern long sum(long, long, long, long, long, long, long, long, long);
extern int reflect(int);
extern int adjust(int);
extern int actions;

#ifdef DRIVER
#include <stdarg.h>

int *published;
static int total;
int actions;
int reflect(int n) { return n; }
int adjust(int n) { return n + 10; }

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
int selected(int, int);
int initialized(int);
long assigned(int, void *);
int falling(int, int);
int pinned(int);
int narrowed(int);
int escaped(int);
int with_cleanup(int);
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
    if (selected(-1, 11) != -5 || selected(3, 10) != -5) return 5;
    if (selected(1, -42) != -42 || selected(0, 71) != 81 || selected(2, -1) != -1) return 6;
    if (assigned(0, &n) != -9 || assigned(1, &n) != 112 || total != 112) return 7;
    if (falling(0, -42) != -35 || falling(1, -42) != 2 || falling(2, -42) != -5) return 8;
    if (pinned(-336) != -336 || narrowed(300) != 44 || escaped(-33) != -33) return 9;
    if (with_cleanup(7) != 7 || actions != 1) return 10;
    if (initialized(-41) != -41) return 11;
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

// A switch can pass a result through a local and an empty hook macro.
int selected(int op, int n) {
    int r = -5;
    if (op >= 0) {
        switch (op) {
        case 0: r = adjust(n); break;
        case 1: case 2: r = reflect(n); break;
        default: (void)0;
        }
    }
    (void)0;
    return r;
}
int initialized(int x) {
    int r = reflect(x);
    return r;
}
long assigned(int test, void *p) {
    long r = -9;
    if (test) r = side(p);
    return r;
}

// Preserve fallthrough, conversions, observable stores and cleanup.
int falling(int op, int n) {
    int r = -5;
    switch (op) {
    case 0: r = reflect(n);
    case 1: r += 7; break;
    }
    return r;
}
int pinned(int n) { volatile int r; r = reflect(n); return r; }
int narrowed(int n) { unsigned char r; r = reflect(n); return r; }
int escaped(int n) { int r; published = &r; r = reflect(n); return r; }
static void note(int *p) { if (*p == 7) ++actions; }
int with_cleanup(int n) {
    int r __attribute__((cleanup(note)));
    r = reflect(n);
    return r;
}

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
