// expect-error: argument of type 'double' matches no member of transparent union 'union (anonymous)'
typedef union { int *i; long *l; } P __attribute__((__transparent_union__));
int f(P p) { return *p.i; }
int main(void) { return f(1.5); }
