// expect-error: invalid __VA_OPT__ operand
#define INVALID(...) __VA_OPT__(__VA_OPT__(1))
