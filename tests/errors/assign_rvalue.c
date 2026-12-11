// expect-error: cannot assign: expression is not assignable
// expect-error: cannot increment: expression is not assignable
int g(void);
int main(void) { int x = 0; (x + 1) = 2; g()++; return x; }
