// GNU block-scope functions. Check every result without a reference
// compiler, as Clang has no support for this extension.
#include <stdarg.h>

static int invoke(int (*callback)(int), int n) {
    return callback(n);
}

static int exercise(int seed) {
    int outer = seed;
    int history[5] = {0};
    int offset(int x) { return x + 7; }
    int add(int delta) {
        int next = outer + delta;
        outer = next;
        return outer;
    }
    if (invoke(offset, seed) != seed + 7) return 1;
    if (add(2) != seed + 2 || outer != seed + 2) return 2;

    auto int left(int);
    int right(int n) { return n > 0 ? left(n - 1) : add(3); }
    int left(int n) { return n > 0 ? right(n - 1) : add(4); }
    if (left(5) != seed + 5) return 3;

    int record(int n) {
        if (n) record(n - 1);
        int base = n;
        int inner(int delta) { return history[base] = outer + delta; }
        return inner(base);
    }
    if (record(4) != seed + 9) return 4;
    for (int i = 0; i < 5; ++i) if (history[i] != seed + 5 + i) return 5;
    {
        int outer = 100;
        int add(int delta) { return outer -= delta; }
        if (add(8) != 92 || outer != 92) return 6;
    }
    int sum(int count, ...) {
        va_list args;
        va_start(args, count);
        int result = outer;
        while (count--) result += va_arg(args, int);
        va_end(args);
        return result;
    }
    if (sum(3, 1, 2, 3) != seed + 11) return 7;
    if (outer != seed + 5) return 8;
    return 0;
}

static int captured_bounds(int n, int m) {
    int rows = n, cols = m;
    typedef int row[m++];
    row a[n++];
    typedef struct { int x; short b[m]; int y; } packet;
    packet item, copy;
    int value(int i, int j) {
        int inner(int plus) { return a[i][j] + (int)sizeof(row) + plus; }
        return inner(11) + sizeof a;
    }
    packet get(void) { return item; }
    int bytes(int adjust) { return sizeof(packet) + adjust + item.y; }
    a[1][1] = 982;
    item.x = 21;
    item.b[1] = 783;
    item.y = 92;
    copy = get();
    item.b[1] = 0;
    if (n != rows + 1 || m != cols + 1) return 9;
    if (value(1, 1) != 993 + (rows + 1) * cols * (int)sizeof(int)) return 10;
    if (copy.x != 21 || copy.b[1] != 783 || copy.y != 92) return 11;
    if (bytes(7) != sizeof(packet) + 99) return 12;
    return 0;
}

static int calls;
static int width(unsigned char *n) { ++calls; return *n; }

static __attribute__((noinline)) int legacy_rows(matrix, n, k)
    unsigned char n;
    int k;
    int matrix[2][width(&n)];
{
    return sizeof matrix[0] + matrix[k][n - 1];
}

static int legacy_nested(int n, ...) {
    va_list args;
    va_start(args, n);
    int x[2][4] = {{}, {11, 22, 33, 44}};
    int read_row(a)
        int a[2][va_arg(args, int)];
    {
        return sizeof a[0] + a[1][n-1];
    }
    int result = read_row(x);
    va_end(args);
    if (result != 60) return 13;
    if (legacy_rows(x, (unsigned char)n, 1) != 60 || calls != 1) return 14;
    return 0;
}

int main(void) {
    int error = exercise(11);
    if (!error) error = exercise(-7);
    if (!error) error = captured_bounds(5, 3);
    if (!error) error = captured_bounds(10, 8);
    if (!error) error = legacy_nested(4, 4);
    return error;
}
