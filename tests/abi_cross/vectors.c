/* Exercise SysV register widths independently of the width of a C object.
   The same source is compiled by Clang and Stogir on either side of the call. */
#include <stdarg.h>
typedef unsigned v __attribute__((vector_size(WIDTH)));
typedef float f __attribute__((vector_size(WIDTH)));
typedef struct { v items[1]; } row;
typedef union { v x; f y; } overlay;
typedef union { v x; unsigned word; } mixed;
typedef v (*binary)(v, v);

v add(v, v);
f sub(f, f);
v forward(binary, v, v);
v nested(binary, v, v, v);
row wrap(row, overlay);
mixed in_memory(mixed, v);
v many(v, v, v, v, v, v, v, v, v, v);
v unnamed(v, int, ...);

#ifdef CALLEE
v add(v a, v b) { return a + b; }
f sub(f a, f b) { return a - b; }
v forward(binary op, v a, v b) { return op(b, a); }
v nested(binary op, v a, v b, v c) { return op(a, b) + c; }
row wrap(row a, overlay b) { a.items[0] += b.x; return a; }
mixed in_memory(mixed a, v b) { a.x += b; return a; }
v many(v a, v b, v c, v d, v e, v g, v h, v i, v j, v k) {
    return a - b + c - d + e - g + h - i + j - k;
}
v unnamed(v first, int n, ...) {
    va_list ap;
    va_start(ap, n);
    double d = va_arg(ap, double);
    v a = va_arg(ap, v);
    unsigned u = va_arg(ap, unsigned);
    v b = va_arg(ap, v);
    va_end(ap);
    return first + a + b + (unsigned)d + u;
}
#else
static int check(v got, unsigned offset, unsigned stride) {
    for (unsigned i = 0; i < WIDTH / 4; ++i)
        if (got[i] != offset + i * stride) return 0;
    return 1;
}
int main(void) {
    v a, b, c;
    f x, y;
    for (unsigned i = 0; i < WIDTH / 4; ++i) {
        a[i] = 50 + 5 * i;
        b[i] = 27 + 3 * i;
        c[i] = 9 + 8 * i;
        x[i] = 3.5f + 4 * i;
        y[i] = 2.25f + i;
    }
    if (!check(add(a, b), 77, 8)) return 1;
    f z = sub(x, y);
    for (unsigned i = 0; i < WIDTH / 4; ++i)
        if (z[i] != 1.25f + 3 * i) return 2;
    if (!check(forward(add, a, b), 77, 8)) return 3;
    if (!check(nested(add, a, b, c), 86, 16)) return 4;
    row r;
    overlay o;
    mixed m;
    r.items[0] = a;
    o.x = c;
    m.x = b;
    r = wrap(r, o);
    if (!check(r.items[0], 59, 13)) return 5;
    m = in_memory(m, c);
    if (!check(m.x, 36, 11)) return 6;
    if (!check(many(a, b, c, b, a, c, b, c, a, b), 87, 1)) return 7;
    if (!check(unnamed(b, 4, 3.0, a, 15u, c), 104, 16)) return 8;
    return 0;
}
#endif
