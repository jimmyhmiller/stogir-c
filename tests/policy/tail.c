typedef unsigned long (*callback)(unsigned long);
static unsigned long inc(unsigned long x) { return x + 1; }
static callback volatile target = inc;

__attribute__((noinline)) static unsigned long invoke(callback cb, unsigned long x) {
    return cb(x);
}

__attribute__((noinline)) static unsigned long sum(unsigned long n, unsigned long x) {
    if (n == 0) return x;
    return sum(n - 1, x + n);
}

int main(void) {
    unsigned long x = 0;
    for (unsigned i = 0; i < 117; i++) x = invoke(target, x);
    return sum(233, x) != 27378;
}
