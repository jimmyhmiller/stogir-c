/* Switches in loops, which go by tables of addresses, in a file that has a variable of each thread as well. */
#include <stdio.h>
#define MACHINE(name, a, b, c)                                                     \
    __attribute__((noinline)) static unsigned name(const unsigned char *at, unsigned x) { \
        for (;;) switch (*at++) {                                                  \
            case 0: return x;                                                      \
            case 1: x += a; break;                                                 \
            case 2: x *= b; break;                                                 \
            case 3: x ^= x >> c; break;                                            \
            case 4: x = x << c | x >> (32 - c); break;                             \
            case 5: x -= at[0]; break;                                             \
            case 6: x = ~x; break;                                                 \
            case 7: if (x & 1) at++; break;                                        \
            case 8: x *= x; break;                                                 \
            default: x++;                                                          \
        }                                                                          \
    }
MACHINE(first, 7, 3, 5)
MACHINE(second, 9, 5, 3)
MACHINE(third, 11, 7, 9)
static _Thread_local int seen = 3;
int main(void) {
    const unsigned char code[] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 1, 4, 3, 8, 2, 7, 6, 5, 4, 0, 0, 0};
    for (unsigned k = 0; k < 4; k++) { seen += k; printf("%u %u %u %d\n", first(code, k), second(code, k), third(code, k), seen); }
    return 0;
}
