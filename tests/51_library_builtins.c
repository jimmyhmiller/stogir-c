#include <stdarg.h>
#include <stdio.h>
#include <string.h>

static int first(const char *tag, ...)
{
    va_list lists[2];
    va_list *next = lists;
    va_start(lists[0], tag);
    int value = va_arg(lists[0], int);
    va_end(*next++);
    return next == lists + 1 ? value : -1;
}

int main(void)
{
    int i = 0, data[3] = { 42, 6, 8 };
    __builtin_prefetch(&data[i++], 0, 2);
    if (i != 1 || first("x", 42) != 42)
        __builtin_abort();
    char *p = __builtin_calloc(5, 1);
    if (!p || *p)
        __builtin_abort();
    p = __builtin_realloc(p, 20);
    if (!p || __builtin_snprintf(p, 20, "%d %lld", data[0], __builtin_llabs(-7)) != 4)
        __builtin_abort();
    if (strcmp(p, "42 7"))
        __builtin_abort();
    __builtin_printf("%s\n", p);
    __builtin_free(p);
    return 0;
}
