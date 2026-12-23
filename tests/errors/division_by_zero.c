// expect-error: division_by_zero.c:8: error: variable length array declaration not allowed at file scope
// expect-error: division_by_zero.c:9: error: value of 'E' is not an integer constant expression
// expect-error: division_by_zero.c:10: error: initializer element of 'global' is not a compile-time constant
// expect-error: division_by_zero.c:11: error: width of bit-field 'f' is not an integer constant expression
// expect-error: division_by_zero.c:12: error: alignment is not an integer constant expression
// expect-error: division_by_zero.c:13: error: array designator must be an integer constant
// expect-error: division_by_zero.c:14: error: _Static_assert failed: "x"
int size[3 + 1 / 0];
enum { E = 1 / 0 };
int global = 1 / 0;
struct s { int f : 3 + 1 % 0; };
_Alignas(8 + 1 / 0) int aligned;
int list[4] = { [1 / 0] = 7 };
_Static_assert(1 / 0 == 0, "x");
