// Extracting a field must use the bytes captured at the copy, including
// any partial updates through aliases. Check the full vector as well.
#include <stdio.h>
#include <string.h>
typedef float vec __attribute__((vector_size(16)));
typedef union {
    vec v;
    unsigned u[4];
    unsigned char byte[16];
} block;
#define KEEP static __attribute__((noinline))

KEEP float lane(float x)
{
    vec a = { x };
    vec b = a;
    return b[0];
}

KEEP float low(vec v)
{
    return v[0];
}

KEEP unsigned update(block *source, unsigned char *alias, int when, unsigned bits)
{
    source->u[1] = bits;
    if (when == 1) *alias = 0x5a;
    block copy;
    copy.v = source->v;
    if (when == 2) *alias = 0x6b;
    if (when == 3) copy.byte[5] = 0x7c;
    return copy.u[1];
}

KEEP float fetch(volatile vec *p, vec *whole)
{
    vec saved = *p;
    *p = (vec){ 1, 2, 3, 4 };
    *whole = saved;
    return saved[0];
}

int main(void)
{
    static const unsigned values[] = { 0, 0x80000000, 0x3f000000, 0x7fc0ef01, 0x7f800000 };
    for (unsigned k = 0; k < sizeof values / sizeof values[0]; ++k) {
        block v = { .u = { values[k], 0, 0x23456789, 0x3f800000 } };
        unsigned bits;
        float x = lane(v.v[0]);
        memcpy(&bits, &x, sizeof x);
        if (bits != values[k]) return 1;
        x = low(v.v);
        memcpy(&bits, &x, sizeof x);
        if (bits != values[k]) return 2;
        volatile vec live = v.v;
        vec whole;
        x = fetch(&live, &whole);
        memcpy(&bits, &x, sizeof x);
        if (bits != values[k] || memcmp(&whole, &v, sizeof v) || live[0] != 1) return 3;
        for (unsigned i = 0; i < 16; ++i) {
            for (int m = 0; m < 4; ++m) {
                block expected = v;
                expected.u[1] = values[k];
                if (m == 1) expected.byte[i] = 0x5a;
                block copied = expected;
                if (m == 2) expected.byte[i] = 0x6b;
                if (m == 3) copied.byte[5] = 0x7c;
                if (update(&v, &v.byte[i], m, values[k]) != copied.u[1]) return 4;
                if (memcmp(&v, &expected, sizeof v)) return 5;
            }
        }
    }
    puts("ok");
    return 0;
}
