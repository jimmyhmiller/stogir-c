// expect-error: variable length array parameters are not supported in old-style function definitions
// clang-accepts: valid C89-style code this compiler does not implement
int f(n, a) int n; int a[n]; { return a[0]; }
int main(void) { int x[1] = {0}; return f(1, x); }
