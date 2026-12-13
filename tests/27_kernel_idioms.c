#include <stdio.h>
#include <stddef.h>

_Static_assert(sizeof("hello") - 1 == __builtin_strlen("hello"), "metadata");
_Static_assert(__builtin_strlen("ab\0cd") == 2, "first terminator");
_Static_assert(__builtin_strlen("ab\0cd" + 3) == 2, "tail");
#ifndef __clang__
_Static_assert(__builtin_strnlen("abcdef", 4) == 4, "bounded");
#endif

_Static_assert(__builtin_strcmp("a\0x", "a\0y") == 0, "terminator");
_Static_assert(__builtin_memcmp("a\0x", "a\0y", 3) < 0, "raw bytes");
_Static_assert(__builtin_strncmp("abc", "abd", 2) == 0, "bounded");
_Static_assert(__builtin_strcmp("x\377" + 1, "\x7f") > 0, "unsigned bytes");

#define PARAM(s) ((s)[0] ? (s) : NULL)
static const char *empty_param = PARAM("");
static const char *full_param = PARAM("filter");
static int second_char = "xy"[1];
static int wide_char = L"abc"[2];

struct links {
    long count;
    struct {
        long next;
        long prev;
    } link[4];
};
struct nested {
    const char *type;
    union {
        struct { const char *name; int size, align, sign, flags; };
        void (*define)(void);
    };
};
static const struct nested fields[] = {
    { .type = "short", .name = "id", .size = 2, .align = 2, 1, .flags = 7 },
};
static const struct links table[] = {
    [0].link[2].next = 23, 35,
    [1].link[0].prev = 45, 7, 8,
};
struct data { int size; };
static inline int get(struct data d) { return ++d.size; }
static inline unsigned total(void) {
    static const unsigned char widths[] = { 3, 1, 4, 1, 5, 9 };
    unsigned n = 0;
    for (int i = 0; i < sizeof(widths); ++i) n += widths[i];
    return n;
}
static __attribute__((noinline)) size_t offset(int n) {
    return __builtin_offsetof(struct links, link[n].prev);
}
struct buffer { unsigned char a[12], b[10]; };
static __attribute__((noinline)) size_t capacity(struct buffer *p) {
    return __builtin_object_size(p->a + 2, 1);
}
static void callback(void) {}
extern int never_defined;
static inline void unused(void) {
    static int *p __attribute__((used)) = &never_defined;
}
int main(void) {
    printf("%d %s %d %d\n", empty_param == NULL, full_param, second_char, wide_char);
    struct data d = {7};
    struct buffer b;
    int n = 1;
    size_t off = __builtin_offsetof(struct links, link[n++].prev);
    printf("%zu %zu %d %zu %d %d %u %d\n", off, offset(3), n, capacity(&b),
           get(d), d.size, total(), callback != NULL);
    printf("%d %d %ld %ld %ld %ld\n", fields[0].sign, fields[0].flags,
           table[0].link[2].next, table[0].link[2].prev,
           table[1].link[1].next, table[1].link[1].prev);
}
