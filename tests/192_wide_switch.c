// A switch compares in the whole promoted type of its operand: all 128 bits of
// an __int128, with labels past 64 bits and GNU ranges over that line, and the
// labels converted to that type first.
#include <stdio.h>
typedef __int128 S;
typedef unsigned __int128 U;
#define B(h, l) ((S)(((U)(h) << 64) | (U)(l)))
#define UB(h, l) (((U)(h) << 64) | (U)(l))
#define NI __attribute__((noinline))

NI int small(S v) { switch (v) { case 0: return 1; case 1: return 2; case 2: return 3; case -1: return 4; default: return 0; } }
NI int usmall(U v) { switch (v) { case 0: return 1; case 7: return 2; case -1: return 3; default: return 0; } }

NI int far(S v)
{
    switch (v) {
        case B(1, 0): return 1;
        case B(1, 5): return 2;
        case B(2, 5): return 3;
        case 5: return 4;
        case -B(1, 5): return 5;
        case B(0x7fffffffffffffff, 0xffffffffffffffff): return 6;
        case B(0x8000000000000000, 0): return 7;
        case 0xffffffffffffffffULL: return 8;
    }
    return 0;
}

NI int ranges(S v)
{
    int r = 0;
    switch (v) {
        case -10 ... 10: r += 1; // over the sign
        case B(0, 0xfffffffffffffff0) ... B(1, 15): r += 2; break; // over 64 bits
        case B(3, 0) ... B(5, 9): r += 4; break;
        case B(9, 100) ... B(9, 5000): r += 8; break;
        case B(-4, 0) ... B(-2, 7): r += 16; break;
        case B(9, 9) ... B(9, 8): r += 99; break; // nothing
        default: r += 32;
    }
    return r;
}

NI int uranges(U v)
{
    switch (v) {
        case 0 ... 3: return 1;
        case UB(0, 0xffffffffffffffff) ... UB(1, 0): return 2;
        case UB(0x7fffffffffffffff, 0) ... UB(0x8000000000000000, 9): return 3;
        case UB(0xffffffffffffffff, 5) ... UB(0xffffffffffffffff, 0xffffffffffffffff): return 4;
        default: return 0;
    }
}

// Many labels with one high word, and a run of them that is one range.
NI int many(U v)
{
    switch (v) {
#define C(n) case UB(7, n): return n;
        C(0) C(1) C(2) C(3) C(4) C(5) C(6) C(17) C(18) C(1000)
        case UB(7, 20): case UB(7, 21): case UB(7, 22): return 20;
        case 20: case 21: case 22: return 21;
        case UB(0, 0xffffffffffffffff): case UB(1, 0): case UB(1, 1): return 22;
    }
    return -1;
}

// Known when compiled.
static int known(void)
{
    int r = 0;
    switch (B(1, 0)) { case 0: r += 1; break; case B(1, 0): r += 2; break; default: r += 4; }
    switch ((U)-1) { case -1: r += 8; break; default: r += 16; }
    switch (B(1, 3)) { case 0 ... 9: r += 32; break; case B(0, 10) ... B(1, 3): r += 64; }
    return r;
}
static inline int chosen(S v) { switch (v) { case 0: return 1; case B(1, 0): return 2; default: return 3; } }

// Narrower: labels become the type of the operand, up to its ends.
NI int words(unsigned long long v)
{
    switch (v) {
        case -1: return 1;
        case 0x7fffffffffffffff ... 0x8000000000000001: return 2;
        case 0: return 3;
        default: return 0;
    }
}
NI int longs(long long v)
{
    switch (v) {
        case 0x7fffffffffffffff: case -0x7fffffffffffffff - 1: return 1;
        case -5000 ... 5000: return 2;
        default: return 0;
    }
}
NI int uints(unsigned v) { switch (v) { case -1: return 1; case 0x7ffffffe ... 0x80000005: return 2; default: return 0; } }
NI int cut(int v) { switch (v) { case (int)0x100000003LL: return 1; case 9 ... 3: return 2; default: return 0; } }

// Labels that are no strict constant expressions, but that compilers fold.
struct at { char c; int f; short g[4]; };
static const int held = 7;
const int shown = 8;
enum { FAR = 0x500000000LL };
NI int folded(long long v)
{
    const int own = 9;
    switch (v) {
        case held: return 1;
        case shown + 10: return 2;
        case own: return 3;
        case (long)&((struct at *)0)->f: return 4;
        case (char *)&((struct at *)0)->g[1] - (char *)0: return 5;
        case (int)1.5: return 6;
        case __builtin_constant_p(3) + 1: return 7;
        case __builtin_choose_expr(1, 20, 21): return 8;
        case FAR: return 9;
        default: return 0;
    }
}

int main(void)
{
    static const unsigned long long hs[] = { 0, 1, 2, 3, 4, 5, 6, 7, 9, -1, -2, -3, -4, -5, 0x7fffffffffffffff, 0x8000000000000000 };
    static const unsigned long long ls[] = { 0, 1, 2, 3, 4, 5, 7, 8, 9, 10, 11, 15, 16, 17, 20, 22, 23, 99, 100, 1000, 5000, 5001,
        0x7ffffffe, 0x80000005, 0xffffffff, 0x100000001, 0x7fffffffffffffff, 0x8000000000000000, 0x8000000000000002,
        0xffffffffffffffef, 0xfffffffffffffff0, -11, -10, -5, -1 };
    for (int i = 0; i < (int)(sizeof hs / sizeof *hs); i++)
        for (int j = 0; j < (int)(sizeof ls / sizeof *ls); j++) {
            S v = B(hs[i], ls[j]);
            printf("%d,%d: %d %d %d %d %d %d %d\n", i, j, small(v), usmall(v), far(v), ranges(v), uranges(v), many(v), chosen(v));
        }
    for (int j = 0; j < (int)(sizeof ls / sizeof *ls); j++)
        printf("%d: %d %d %d %d\n", j, words(ls[j]), longs(ls[j]), uints(ls[j]), cut(ls[j]));
    for (long long i = -3; i < 30; i++) printf("%d%d ", folded(i), folded(FAR + i));
    printf("%d %d %d %d\n", known(), chosen(0), chosen(B(1, 0)), chosen(B(2, 0)));
}
