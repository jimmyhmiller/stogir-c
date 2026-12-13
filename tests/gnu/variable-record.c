// GNU variable-sized fields have one saved bound per declaration.
// Exercise the size calculation, field offsets, copies and pointer stride.
#include <stddef.h>
#include <stdarg.h>

static int records(int n) {
    int count = n;
    struct packet {
        char tag;
        short x[count++];
        unsigned char y[n];
        int tail;
    };
    if (count != n + 1) return 1;
    size_t tail = (2 + 3 * n + 3) & ~3u;
    if (offsetof(struct packet, y) != 2 + 2 * n ||
        offsetof(struct packet, tail) != tail ||
        sizeof(struct packet) != tail + 4) return 2;
    struct packet a[3];
    struct packet *q = &a[2];
    if ((char *)q - (char *)a != 2 * sizeof *q || q - a != 2) return 3;
    a[0].tail = 67;
    q->tag = 3;
    q->x[n - 1] = 501;
    q->y[n - 1] = 149;
    q->tail = 98765;
    a[1] = ({ struct packet tmp; tmp = *q; *q = tmp; });
    q->tail = 0;
    if (a[0].tail != 67 || a[1].tag != 3 || a[1].x[n - 1] != 501 ||
        a[1].y[n - 1] != 149 || a[1].tail != 98765) return 4;
    struct packed {
        char v[n];
        unsigned mask : 5;
        short last;
    } __attribute__((packed)) p;
    p.mask = 17;
    p.last = 56;
    if (p.mask != 17 || p.last != 56 || sizeof p != n + 3) return 5;
    union bytes { char c[n]; int fixed; };
    if (sizeof(union bytes) != (n < 4 ? 4 : ((n + 3) & ~3))) return 6;
    struct outer { char c[n]; struct { int value; }; char end; } s;
    s.value = 1234;
    if (offsetof(struct outer, value) != ((n + 3) & ~3) || s.value != 1234) return 7;
    typedef int row[n];
    struct matrix { char id; row data[n]; };
    if (offsetof(struct matrix, data[n - 1][n - 1]) != n * n * sizeof(int)) return 8;
    if (count != n + 1) return 9;
    return 0;
}

#if defined(__x86_64__) || defined(__i386__)
static int read_records(int n, ...) {
    struct item { unsigned char data[n]; } a, b;
    va_list ap;
    va_start(ap, n);
    a = va_arg(ap, struct item);
    b = va_arg(ap, struct item);
    int tag = va_arg(ap, int);
    va_end(ap);
    return a.data[n - 1] + b.data[0] + tag;
}

static int pass_records(int n) {
    struct item { unsigned char data[n]; } a, b;
    a.data[n - 1] = 114;
    b.data[0] = 23;
    return read_records(n, a, b, 7) == 144 ? 0 : 10;
}
#endif

int main(void) {
    for (int n = 1; n < 37; ++n) {
        int code = records(n);
        if (code) return code;
#if defined(__x86_64__) || defined(__i386__)
        code = pass_records(n);
        if (code) return code;
#endif
    }
    return 0;
}
