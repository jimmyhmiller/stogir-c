#if !__has_attribute(ifunc) || !__has_attribute(__ifunc__)
#error missing indirect function support
#endif

typedef int arithmetic(int, int);
static int add(int a, int b) { return a + b; }
static int sub(int a, int b) { return a - b; }
static arithmetic *pick_add(void) { return add; }

int plus(int, int) __attribute__((ifunc("pick_add")));
static int minus(int, int) __attribute__((__ifunc__("pick_sub")));
int hidden_sum(int, int) __attribute__((ifunc("pick_add"), visibility("hidden")));
static arithmetic *pick_sub(void) { return sub; }

int run(void) {
    arithmetic *volatile op = plus;
    if (op(17, 25) != 42 || plus(3, 5) != 8) return 1;
    if (minus(71, 29) != 42 || hidden_sum(15, 27) != 42) return 2;
    return 0;
}

#ifndef SHARED
int main(void) { return run(); }
#endif
