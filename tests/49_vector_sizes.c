// GNU short vectors and vectors larger than an XMM register.
#include <stdio.h>

typedef unsigned char bytes4 __attribute__((vector_size(4)));
typedef unsigned words2 __attribute__((vector_size(8)));
typedef unsigned words8 __attribute__((vector_size(32)));
typedef unsigned words16 __attribute__((vector_size(64)));
typedef float floats8 __attribute__((vector_size(32)));
#define OUTLINE __attribute__((noinline))

static OUTLINE bytes4 add(bytes4 x, bytes4 y) { return x + y; }
static OUTLINE words2 scale(words2 x) { return x * 4 + 1; }
static OUTLINE words8 combine(words8 x, words8 y) { return (x + y) ^ 3; }
static OUTLINE words16 twice(words16 x) { return x * 2; }
static OUTLINE floats8 reflect(floats8 x) { return -x + 2.0f; }

int main(void) {
    bytes4 b = add((bytes4){11,22,33,254}, (bytes4){5,6,7,8});
    words2 w = scale((words2){12,45});
    words8 x = {1,2,3,4,5,6,7,8}, y = {9,8,1,2,7,8,3,5};
    words8 r = combine(x, y);
    words16 z = twice((words16){1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16});
    floats8 f = reflect((floats8){1,2,3,4,5,6,7,8});
    x += y;
    // The int constant and the entire vector have the same size. Arithmetic
    // broadcasts, while the explicit cast preserves the source's bits.
    unsigned packed = 0x04030201u;
    bytes4 bits = (bytes4)packed;
    bytes4 delta = bits + 1;
    delta += 2;
    volatile unsigned char step = 1;
    bytes4 step_once = delta + step++;
    printf("%u %u %u %u %u %u\n", (unsigned)bits, delta[1], delta[3],
           step_once[0], step_once[2], step);
    printf("%u %u %d %d\n", w[0], w[1], b[0], b[3]);
    for (int i = 0; i < 8; i++)
        printf("%u %u %.2f %u %u\n", r[i], x[i], (double)f[i], z[i], z[i + 8]);
    return 0;
}
