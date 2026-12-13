#include <stdio.h>
#include <stddef.h>
#define IS_CONSTANT(x) (sizeof(int) == sizeof(*(8 ? (void *)((long)(x) * 0L) : (int *)8)))
_Static_assert(IS_CONSTANT(123), "null pointer constant");
_Static_assert(__builtin_popcount(0x80800001) == 3, "popcount");
_Static_assert(__builtin_ctzll(1ULL << 37) == 37, "ctz");
_Static_assert(__builtin_clz(16) == 27, "clz");
#define FIELD(x, y) (x) + y ## data
#define STRINGIFY_1(x) #x
#define STRINGIFY(x) STRINGIFY_1(x)
#define DIAG(x) _Pragma(STRINGIFY(GCC diagnostic x))
DIAG(push)
struct val { int n; };
struct entry { struct val value; const char *name; };
static struct entry one = { .value = (struct val){5}, .name = "hello" };
static struct val *another = &((struct entry[]){{.value = {42}}})[0].value;
static void *ptr = &(struct val){60};
static const size_t off = (size_t)&((struct { long pad; int a[9]; } *)0)->a[4];
DIAG(pop)
static int enter_loop(int x) {
    goto inside;
    do {
        x *= 2;
inside:
        ++x;
    } while (x < 9);
    return x;
}
int main(void) {
    int data = 4;
    printf("%d %s %d %d %zu %d %d\n", one.value.n, one.name, another->n,
           ((struct val *)ptr)->n, off, FIELD(5,), enter_loop(2));
}
