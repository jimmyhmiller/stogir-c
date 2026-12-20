#include <string.h>

/* Exercise both ordinary calls and the checked builtins in system headers.
 * Keep some result uses after the call and leave others in tail position. */
static void *volatile seen;
void *run_copy(void *a, const void *b, size_t n) {
    seen = memcpy(a, b, n);
    return seen;
}
void *run_move(void *a, const void *b, size_t n) { return memmove(a, b, n); }
void *run_set(void *a, int b, size_t n) { return (memset)(a, b, n); }
void discard_copy(void *a, const void *b, size_t n) { (memcpy)(a, b, n); }
int run_cmp(const void *a, const void *b, size_t n) { return memcmp(a, b, n); }
size_t run_span(const char *p, const char *q) { return strcspn(p, q); }
