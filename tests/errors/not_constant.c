// expect-error: not_constant.c:8: error: value of 'E' is not an integer constant expression
// expect-error: not_constant.c:9: error: value of 'F' is not an integer constant expression
// expect-error: not_constant.c:10: error: width of bit-field 'f' is not an integer constant expression
// expect-error: not_constant.c:11: error: bit-field 'f' has negative width
// expect-error: not_constant.c:12: error: alignment is not an integer constant expression
// expect-error: not_constant.c:13: error: bit-field '' has negative width
int n;
enum { E = n };
enum { F = 1.5 };
struct s { int f : n; };
struct t { int f : -2; };
int x __attribute__((aligned(n)));
unsigned long bug = sizeof(struct { int : -!!(1); }); // BUILD_BUG_ON_ZERO(1)
