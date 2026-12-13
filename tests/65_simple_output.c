#include <stdio.h>
#include <stdarg.h>

static int visits;

static FILE *stream(void) {
    visits++;
    return stdout;
}

static void formats(int which, ...) {
    va_list ap;
    va_start(ap, which);
    if (which) vprintf("literal\n", ap);
    else vfprintf(stream(), "stream\n", ap);
    va_end(ap);
}

int main(void) {
    printf("literal\n");
    printf("x");
    printf("%s", " %d is text, including percent\n");
    printf("%c", 'z');
    printf("%s\n", visits++ ? "wrong" : "value");
    printf("%% remains a single percent\n");
    fprintf(stream(), "c");
    fprintf(stream(), "%s", "d");
    fprintf(stream(), "%c", 'e');
    fprintf(stream(), "longer\n");
    int count = printf("return\n");
    formats(0);
    formats(1);
    printf("%d %d\n", count, visits);
    return visits != 6 || count != 7;
}
