// expect-error: __c11_atomic_fetch_or needs a pointer to an integer, not '_Atomic double *'
#include <stdatomic.h>
_Atomic double d;
int main(void) { atomic_fetch_or(&d, 1); return 0; }
