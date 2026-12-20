// Link this file once as a shared library and once as an executable.
// The executable supplies different definitions for the public symbols.
#ifdef DRIVER
unsigned api(unsigned x) { return x + 10; }
unsigned ordinary(unsigned x) { return x + 20; }
unsigned replacement(unsigned x) { return x + 40; }
unsigned total(unsigned);
int main(void) {
    unsigned a = LOCAL ? 1 : 10;
    unsigned b = LOCAL || HIDDEN ? 2 : 20;
    return total(7) != 7 * 5 + a + b + 3 + 40 + 5;
}
#else
#define EXPORT __attribute__((visibility("default")))
EXPORT unsigned api(unsigned x) { return x + 1; }
unsigned ordinary(unsigned x) { return x + 2; }
__attribute__((visibility("hidden"))) unsigned internal(unsigned x) { return x + 3; }
EXPORT __attribute__((weak)) unsigned replacement(unsigned x) { return x + 4; }
EXPORT __attribute__((noinline)) unsigned separate(unsigned x) { return x + 5; }
EXPORT __attribute__((noreturn)) void stop(void) { __builtin_trap(); }
EXPORT unsigned check_stop(unsigned x) {
    if (!x) stop();
    return x;
}
// One caller in this file still leaves a public definition for other files.
// Keep the body over the -O2 small-function limit even when each unsigned
// step needs just a multiply and xor and the saved call is discounted.
#define STEP(x) ((x) * 37u ^ 12345u)
#define FOUR(x) STEP(STEP(STEP(STEP(x))))
EXPORT unsigned large_api(unsigned x) { return FOUR(FOUR(FOUR(FOUR(FOUR(x))))); }
EXPORT unsigned check_large(unsigned x) { return large_api(x) + 1; }
EXPORT unsigned total(unsigned x) {
    return api(x) + ordinary(x) + internal(x) + replacement(x) + separate(x);
}
#endif
