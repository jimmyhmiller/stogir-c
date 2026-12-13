#include <stdio.h>

#define VALUE (1 == 1)
#define FLAG_VALUE 0x20
#define FIELD(dummy, field, suffix) field##_##suffix
#define PICK(dummy, f, v, impl, ...) impl
#define DEFINE(args...) PICK(0, ##args, FIELD)(0, ##args)

struct inner { int v; };
struct outer { int prefix; struct inner member; };
static struct inner *ptr = &((struct outer){ 1, { 47 } }).member;

static const unsigned char base = (unsigned char)257;
static const int max_count = base + 65;
static int example(void) {
    const int count = 7;
    static const int low = 2;
    static const int total = max_count + low;
    static unsigned table[] = { total | 128U, __builtin_bswap16(count + 1) };
    return table[0] + table[1];
}

static __attribute__((noinline)) void stop(void) {
    __builtin_trap();
}

static __attribute__((noinline)) void may_return(int ok) {
    (void)({ if (ok) return; 1; });
    stop();
}

int main(void) {
    may_return(1);
    printf("%d %d %d\n", ptr->v, example(), DEFINE(FLAG, VALUE));
    return 0;
}
