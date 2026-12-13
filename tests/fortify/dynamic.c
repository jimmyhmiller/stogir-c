// These queries must never repeat an allocation or an increment.
#include <stdlib.h>
#include <string.h>

#define D(p, m) __builtin_dynamic_object_size(p, m)
#define S(p, m) __builtin_object_size(p, m)
#define CHECK(cond) do { if (!(cond)) return __LINE__; } while (0)

struct tail {
    long tag;
    union { unsigned word; char chars[3]; } data;
};
struct padded {
    struct tail header;
    int after;
};

// GNU pointer arithmetic on void pointers uses a one-byte stride.
__attribute__((noinline, noipa, access(read_only, 1, 2), access(write_only, 3, 4)))
static int accesses(const void *src, size_t bytes, int *dst, size_t count, size_t off) {
    CHECK(D(src + off, 0) == bytes - off);
    CHECK(D(dst + off, 0) == sizeof(int) * (count - off));
    return 0;
}

static int allocations;
__attribute__((noinline, alloc_size(2, 3)))
static void *newbuf(int flags, size_t n, size_t width) {
    ++allocations;
    return calloc(n, width);
}

__attribute__((noinline))
static int check(size_t n, size_t i, int c) {
    char vla[n][3], buf[83], other[24];
    struct row { int count; char data[16]; long tag; } rows[n];
    CHECK(D(&rows[i].data[4], 1) == (i < n ? 12 : 0));
    char *a = newbuf(0, n, 5);
    char *b = malloc(n + 3);
    char *p;
    if (c) p = buf + 7;
    else p = other + 2;
    CHECK(D(vla, 0) == n * 3);
    CHECK(D(a, 0) == n * 5);
    CHECK(D(b + i, 1) == (i < n + 3 ? n + 3 - i : 0));
    CHECK(D(p, 0) == (c ? 76 : 22));
    CHECK(D(p - 2, 0) == (c ? 78 : 24));
    CHECK(S(p, 0) == 76 && S(p, 2) == 22);
    CHECK(D(buf + i, 0) == 83 - i);
    CHECK(D(c ? buf : other, 1) == (c ? 83 : 24));
    CHECK(S(buf + ++c, 0) == (size_t)-1);
    CHECK(D(buf + ++c, 3) == 0);
    CHECK(c == (p == buf + 7));
    char *copy = __builtin_memcpy(buf + 3, "ok", 3);
    CHECK(D(copy - 2, 0) == 82);
    char *s = __builtin_strndup("ab\0def", 5);
    CHECK(S(s, 2) == 3);
    free(s);
    free(a);
    free(b);
    return 0;
}

__attribute__((noinline))
static int subobjects(void) {
    struct { char head[10]; char body[10]; } packet;
    char *inside = packet.body;
    CHECK(S(inside - 4, 0) == 14 && S(inside - 4, 2) == 14);
    CHECK(S(inside - 11, 0) == 0);
    struct tail *t = malloc(sizeof(long) + 55);
    struct padded *u = malloc(sizeof *u + 55);
    char matrix[3][7];
    CHECK(S(t->data.chars + 2, 1) == 53);
    CHECK(S(u->header.data.chars + 2, 1) == 1);
    CHECK(S(&matrix[1][2], 0) == 12 && S(&matrix[1][2], 1) == 5);
    free(t);
    free(u);
    return 0;
}

// A returned destination can describe a bound without making the call
// itself a constant expression. Exercise regular and explicit builtins.
static char output[20];
static int transfers(void) {
    if (memcpy(output, "abc", 4) != output) return __LINE__;
    if (strcmp(output, "abc")) return __LINE__;
    int n = 0;
    if (__builtin_memset(output, 'X', ++n) != output) return __LINE__;
    if (n != 1 || output[0] != 'X') return __LINE__;
    return 0;
}

__attribute__((noinline, access(read_write, 1, 2)))
size_t walk(int *base, size_t count, size_t start, int step, int n) {
    int *p = base + start;
    for (int i = 0; i < n; ++i) {
        p = p + step;
        if (!D(p, 0)) return 0;
    }
    return D(p, 0);
}

static int __attribute__((noinline)) pointers(int n, int *other) {
    int array[30];
    int *p = array, *q = array;
    for (int i = 0; i < n; ++i) {
        p++;
        if (i == 2) q = other;
    }
    CHECK(D(p, 0) == (30 - n) * sizeof(int));
    CHECK(D(q, 0) == (size_t)-1);
    CHECK(walk(array, 30, 1, 2, 5) == 19 * sizeof(int));
    CHECK(walk(array, 30, 20, -2, 9) == 28 * sizeof(int));
    CHECK(walk(array, 30, 20, 1, 10) == 0);
    CHECK(walk(array, 30, 7, -1, 0) == 23 * sizeof(int));
    return 0;
}

static int __attribute__((noinline)) loop_sizes(int n, unsigned width, char *unknown) {
    struct { char *p; char unrelated[17]; } box = { unknown };
    CHECK(S(box.p + 1, 0) == (size_t)-1 && D(box.p + 1, 0) == (size_t)-1);
    char a[17], b[31];
    char *p = a + 2;
    for (int i = 0; i < n; ++i)
        if (i == 2) p = b + 5;
    CHECK(S(p, 0) == 26 && S(p, 2) == 15);
    CHECK(D(p, 0) == (n > 2 ? 26 : 15));
    CHECK(D(p + 3, 2) == (n > 2 ? 23 : 12));
    p += 4;
    CHECK(S(p, 0) == 22 && S(p, 2) == 11);
    CHECK(D(p, 0) == (n > 2 ? 22 : 11));

    char *q = __builtin_alloca(10);
    for (int i = 0; i < n; ++i)
        if (i == 1) q = __builtin_alloca(width);
    CHECK(D(q, 0) == (n > 1 ? width : 10));

    char *r = a;
    for (int i = 0; i < n; ++i)
        if (i == 0) r = unknown;
    CHECK(S(r, 0) == (size_t)-1 && D(r, 0) == (size_t)-1);
    char *s = &b[3];
    for (int i = 0; i < n; ++i) s++;
    CHECK(S(s, 0) == 28 && S(s, 2) == 0);
    CHECK(D(s, 0) == 28 - n);
    return 0;
}

static int __attribute__((noinline)) copies(char *source, size_t bound) {
    char *saved = __builtin_strdup(source);
    char *prefix = __builtin_strndup(source, bound++);
    if (!saved || !prefix) return __LINE__;
    source[0] = saved[1] = prefix[2] = 0;
    CHECK(D(saved, 0) == 9 && D(saved, 2) == 9);
    CHECK(D(prefix, 0) == 5 && D(prefix, 2) == 1);
    CHECK(bound == 5);
    free(prefix);
    free(saved);
    CHECK(D(__builtin_strdup(source + bound++), 0) == (size_t)-1);
    CHECK(bound == 5);
    return 0;
}

int main(int argc, char **argv) {
    int space[16];
    char text[] = "original";
    int line = copies(text, argc + 3);
    if (!line) line = loop_sizes(0, 75, text);
    if (!line) line = loop_sizes(4, argc + 31, text);
    if (!line) line = pointers(argc + 3, space);
    if (!line) line = transfers();
    if (!line) line = accesses("source", 7, space, 16, argc + 1);
    if (!line) line = check(argc + 20, argc + 1, 1);
    if (!line) line = check(argc + 6, argc + 39, 0);
    if (!line) line = subobjects();
    return line ? line : allocations != 2;
}
