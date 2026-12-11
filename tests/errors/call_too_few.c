// expect-error: too few arguments to function call, expected 2, have 1
// expect-error: too few arguments to function call, expected 1, have 0
int f(int, int);
int pr(const char *fmt, ...);
int main(void) { pr(); return f(1); }
