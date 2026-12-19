// An old-style definition after a prototype takes its arguments as the prototype
// has them, not promoted (a GNU extension); without one they are promoted.
#include <stdio.h>
int f(float, short, int); float g(float);
int call(void) { return f(1.5f, 7, 3); }
int f(s, n, k) float s; short n; int k; { return (int)(s * 100) + n * 10 + k; }
float g(x) float x; { return x * 2; }
int h(x, c) float x; char c; { return (int)(x * 10) + c; }
int main() { printf("%d %d %g %d\n", call(), f(2.5f, 1, 2), g(3.25f), h(1.5, 4)); return 0; }
