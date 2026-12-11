// expect-error: too many arguments to function call, expected 1, have 3
int f(int);
int main(void) { return f(1, 2, 3); }
