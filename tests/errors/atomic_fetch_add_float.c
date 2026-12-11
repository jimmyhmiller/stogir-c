// expect-error: __c11_atomic_fetch_add needs a pointer to an integer or a pointer, not '_Atomic float *'
// clang-accepts: an extension; C11 §7.17.7.5p1 has the fetch operations for atomic integers and pointers, and GCC rejects it
#include <stdatomic.h>
_Atomic float f;
int main(void) { atomic_fetch_add(&f, 1.0f); return 0; }
