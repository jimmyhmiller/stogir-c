// expect-error: size of array has non-integer type
int f(n, a) float n; int a[n]; { return a[0]; }
