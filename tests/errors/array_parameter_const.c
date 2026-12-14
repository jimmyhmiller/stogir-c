// expect-error: cannot increment: read-only location
void increment(int a[const 3]) { a++; }
