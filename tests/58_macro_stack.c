#include <stdio.h>
#define ADD(a, b) ((a) + (b))
#pragma push_macro("ADD")
#undef ADD
#define ADD(a, b) ((a) - (b))
#pragma push_macro("UNDEFINED")
#define UNDEFINED 17
_Pragma("push_macro(\"ADD\")")
#undef ADD
#define ADD(a, b) ((a) * (b))
enum { a = ADD(3, 4) };
#define RESTORE_ADD _Pragma("pop_macro(\"ADD\")")
RESTORE_ADD
enum { b = ADD(3, 4) };
#pragma pop_macro("UNDEFINED")
#ifdef UNDEFINED
#error macro should no longer be defined
#endif
#pragma pop_macro("ADD")
int main(void) { printf("%d %d %d\n", a, b, ADD(3, 4)); }
