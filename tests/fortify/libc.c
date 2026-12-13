#include <sys/eventfd.h>
#include <stdarg.h>
#include <string.h>
#include <stdio.h>

static int format(char *dst, size_t size, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(dst, size, fmt, ap);
    va_end(ap);
    return n;
}

int main(void) {
    eventfd_t n = 21;
    char a[16], b[16];
    if (format(a, sizeof(a), "%s%u", "item", (unsigned)n) != 6) return 1;
    if (snprintf(b, sizeof(b), "%d", 123) != 3) return 2;
    volatile unsigned count = 7;
    memmove(b + 1, a, count);
    if (strcmp(b, "1item21")) return 3;
    strcpy(a, "AB");
    strcat(a, "CD");
    if (strcmp(a, "ABCD")) return 4;
    memset(a, 'x', count);
    __builtin___memcpy_chk(a + 7, b, count, sizeof(a) - 7);
    return a[0] != 'x' || strcmp(a + 7, "1item21");
}
