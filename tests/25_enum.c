#include <stdio.h>
#include <stdint.h>

enum { BIAS = -1U << 31 };
enum { SMALL = 8 };
_Static_assert(__builtin_types_compatible_p(__typeof__(SMALL), int), "ordinary enumerator type");
enum packed_u { HI = 250, HIGHEST = 255 } __attribute__((packed));
enum packed_s { LO = -123, MID = 7 } __attribute__((packed));
enum wide { NEG = -1, POS = 1ULL << 36 };
enum unsigned_wide { TOP = 1ULL << 63, NEXT };
enum fixed : unsigned short { FIXED = 42 };

_Static_assert(BIAS > 0 && (int)BIAS == BIAS, "unsigned conversion");
_Static_assert(sizeof(enum packed_u) == 1 && sizeof(enum packed_s) == 1, "packed enums");
_Static_assert(sizeof(enum fixed) == 2, "fixed enum");
_Static_assert(sizeof(enum wide) == 8 && sizeof(enum unsigned_wide) == 8, "wide enums");
_Static_assert((enum packed_u)0x1ff == 255 && (enum packed_s)0xff == -1, "constant casts");
_Static_assert(__builtin_types_compatible_p(enum packed_u, unsigned char), "compatible type");
_Static_assert(!__builtin_types_compatible_p(enum wide, int), "distinct type");

static int add_bias(int x) { return (int)(x + BIAS); }
static int agrees(int x) { return add_bias(x) == BIAS; }
static enum packed_u pass(enum packed_u x) { return x; }
int main(void) {
    volatile enum packed_u u = HI;
    volatile enum packed_s s = LO;
    volatile enum wide w = POS;
    volatile enum unsigned_wide v = NEXT;
    volatile enum fixed f = 65535;
    printf("%d %d %d %d %ld %lu %d %d\n", agrees(0), agrees(3), pass(u), s,
           (long)w, (unsigned long)(v >> 1), v > 0, f);
}
