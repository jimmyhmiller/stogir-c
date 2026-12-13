// libc includes stddef.h for individual names before the program includes it.
#define __need_size_t
#include <stddef.h>
#if defined(__need_size_t) || defined(offsetof) || defined(NULL)
#error partial inclusion leaked a name
#endif
static size_t size = sizeof(int);

#define __need_NULL
#define __need_wchar_t
#include <stddef.h>
#if defined(__need_NULL) || defined(__need_wchar_t) || defined(offsetof)
#error partial reinclusion leaked a name
#endif
static wchar_t *str = NULL;

#include <stddef.h>
#include <stddef.h>
struct record { char c; int x; };
static ptrdiff_t offset = offsetof(struct record, x);

int main(void) {
    return str != NULL || size != sizeof(int) || offset != _Alignof(int);
}
