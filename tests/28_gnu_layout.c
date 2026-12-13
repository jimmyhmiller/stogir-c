// Attribute and static initializer idioms from Linux compatibility headers.
#include <stddef.h>
#include <stdio.h>

typedef long long compat_time __attribute__((aligned(4)));
typedef unsigned __attribute__((aligned(2))) word;
struct timestamp {
    unsigned tag;
    compat_time sec, nsec;
};
struct narrow_pair {
    unsigned short tag;
    word x;
};
_Static_assert(sizeof(compat_time) == 8, "size preserved");
_Static_assert(_Alignof(compat_time) == 4, "typedef reduces alignment");
_Static_assert(__builtin_types_compatible_p(compat_time, long long), "compatible typedef");
_Static_assert(offsetof(struct timestamp, sec) == 4, "compat record");
_Static_assert(sizeof(struct timestamp) == 20, "compat record size");
_Static_assert(offsetof(struct narrow_pair, x) == 2, "prefix attribute");

static unsigned char a[4] = ((unsigned char[4]) { 5, 4, 3, 2 });
static int flags[] = { !"abc" ? 0 : 1, !(void *)0 ? 0 : 1 };
typedef int (*op)(int);
static int inc(int x) { return x+1; }
static op element = (inc == (op)0) ? inc : inc;
static int n;
static op pick(void) {
    return (++n == 0) ? inc : inc;
}

int main(void) {
    struct timestamp t = { 1, 0x123456789abLL, -20 };
    char buf[20];
    __builtin_strcpy(buf, "abc");
    __builtin_strncat(buf, "defg", 2);
    char *where = __builtin_memchr(buf, 'e', 5);
    printf("%lld %d %d %d %td %d %d\n", t.sec + t.nsec, element(a[2]),
           flags[0], flags[1], where - buf, __has_builtin(__builtin_memchr),
           __has_attribute(aligned));
    op f = pick();
    printf("%d %d\n", f(5), n);
    return 0;
}
