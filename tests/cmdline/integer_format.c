// Compile the driver independently so libc supplies all expected results.
#ifndef DRIVER
extern int sprintf(char *restrict, const char *restrict, ...);
#define FORMAT(tag, T) \
int format_##tag(char *s, T x) { return sprintf(s, "%" #tag, x); }
FORMAT(d, int)
FORMAT(i, int)
FORMAT(u, unsigned)
FORMAT(o, unsigned)
FORMAT(x, unsigned)
FORMAT(X, unsigned)
int checked(char *s, int x) { return __builtin___sprintf_chk(s, 0, 12, "%d", x); }
int once(char *s, int *x) { return sprintf(s, "%i", (*x)++); }
#else
#include <stdio.h>
#include <limits.h>
#include <string.h>
extern int format_d(char *, int), format_i(char *, int), checked(char *, int), once(char *, int *);
extern int format_u(char *, unsigned), format_x(char *, unsigned);
extern int format_X(char *, unsigned), format_o(char *, unsigned);

static int probe(unsigned x) {
    char a[26], b[26];
    int i = (int)x;
#define CHECK(f, fmt, v) do { \
        memset(a, 0x5a, sizeof a); \
        memset(b, 0x5a, sizeof b); \
        int n = snprintf(a + 5, 16, fmt, v); \
        int m = f(b + 5, v); \
        if (n != m || memcmp(a, b, sizeof a)) { \
            fprintf(stderr, #f "(%u) got %d, expected %d (%s)\n", x, m, n, a + 5); \
            return 1; \
        } \
    } while (0)
    CHECK(format_d, "%d", i);
    CHECK(format_i, "%i", i);
    CHECK(format_x, "%x", x);
    CHECK(format_X, "%X", x);
    CHECK(format_o, "%o", x);
    CHECK(format_u, "%u", x);
    CHECK(checked, "%d", i);
    return 0;
}

int main(void) {
    unsigned x = 1;
    char s[12];
    int value = -199;
    if (once(s, &value) != 4 || strcmp(s, "-199") || value != -198) return 2;
    for (unsigned radix = 2; radix <= 10; radix += 8) {
        for (unsigned p = 1;; p *= radix) {
            for (unsigned d = p - 1; d <= p + 1; ++d) {
                if (probe(d) || probe(0u - d)) return 3;
            }
            if (p > UINT_MAX / radix) break;
        }
    }
    for (int n = 0; n < 100000; ++n) {
        x = 1664525u * x + 1013904223u;
        if (probe(x)) return 4;
    }
    return 0;
}
#endif
