// Called with literals, but also with mutations, jumps and nested inline calls.
#include <stdio.h>
#define INLINE static __attribute__((always_inline)) inline

static volatile int calls;

__attribute__((noinline)) static int slow(int x) {
    ++calls;
    return x * 91;
}

INLINE int choose(unsigned char mode, int x) {
    if ((mode & 3) == 1)
        return x + 23;
    return slow(x);
}

int literal(int x) { return choose((unsigned char)257, x); }
int dynamic(unsigned char mode, int x) { return choose(mode, x); }

INLINE int shorted(int mode, int x) {
    if (mode && slow(x)) return 73;
    if (!mode || slow(x + 1)) return 79;
    return 83;
}

int skip(int x) { return shorted(0, x); }

INLINE int changed(int mode, int x) {
    mode ^= x;
    if (mode == 1) return 13;
    return 17;
}

__attribute__((noinline)) static void update(int *p, int x) { *p = x; }

INLINE int aliased(int mode, int x) {
    update(&mode, x);
    if (mode == 1) return 19;
    return 29;
}

INLINE int labels(int mode, int x) {
    if (x == 2) goto side;
    if (mode == 1) return 31;
    else {
    side:
        return 37;
    }
}

INLINE int cases(int mode, int x) {
    switch (x) {
    case 0:
        if (mode) return 41;
        else {
        case 1:
            return 43;
        }
    default:
        return 47;
    }
}

INLINE int nested(int mode, int x) {
    int y = choose(2, x);
    if (mode != 0) return y + 53;
    return y - 59;
}

INLINE int observed(volatile int mode) {
    if (mode) return 61;
    return 67;
}

int main(void) {
    for (int x = 0; x < 5; ++x) {
        int a = literal(x);
        int b = dynamic(x, x);
        int c = nested(0, x);
        int d = skip(x);
        int e = shorted(1, x);
        printf("%d %d %d %d %d %d %d %d %d %d %d\n", a, b, c, d, e, changed(1, x),
               aliased(1, x), labels(1, x), cases(1, x), observed(0), calls);
    }
}
