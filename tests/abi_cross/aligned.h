struct __attribute__((aligned(32))) A32 { long data[4]; };
struct __attribute__((aligned(64))) A64 { long data[8]; };

long take_aligned(struct A32, struct A64, long);
long take_variadic(int, ...);

typedef int quad_int __attribute__((vector_size(16)));
int take_wide(double, int, ...);
