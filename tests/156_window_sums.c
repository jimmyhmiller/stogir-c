// Several integer recurrences over one sliding input. A single partial
// sum can also use a changing starting point in an enclosing loop.
extern int puts(const char *);
typedef unsigned long long U64;
#define KEEP __attribute__((noinline))
#define MAG(x) ((unsigned)((x) < 0 ? -(x) : (x)))
#define INPUTS \
    int a = x[i], b = x[i-1], c = x[i-2], d = x[i-3], e = x[i-4]; \
    int w = a - b, u = a - 2*b + c, v = a - 3*b + 3*c - d; \
    int z = a - 4*b + 6*c - 4*d + e

KEEP void differences(const int *x, unsigned n, U64 *out)
{
    U64 p = 17, q = 1, r = 999, s = 0, t = 0;
    for (int i = 0; i < (int)n; ++i) {
        INPUTS;
        p += MAG(a);
        q += MAG(w);
        r += MAG(u);
        s += MAG(v);
        t += MAG(z);
    }
    out[0] = p; out[1] = q; out[2] = r; out[3] = s; out[4] = t;
}

KEEP unsigned combined(const int *x, unsigned n, unsigned start, U64 *full)
{
    unsigned partial = start;
    U64 wide = 0;
    for (int i = 0; i < (int)n; ++i) {
        int a = x[i], b = x[i-1], c = x[i-2];
        partial += MAG(a - b);
        wide += MAG(a - 2*b + c);
    }
    *full = wide;
    return partial;
}

#define REGIONS(name, type) \
KEEP unsigned name(const int *x, unsigned first, unsigned width, unsigned rows, U64 *out) \
{ \
    unsigned i = first, end = first; \
    for (unsigned j = 0; j < rows; ++j) { \
        type sum = 0; \
        end += width; \
        for (; i < end; ++i) sum += __builtin_abs(x[i]); \
        out[j] = sum; \
    } \
    return i; \
}
REGIONS(narrow, unsigned)
REGIONS(wide, U64)

KEEP U64 ordered(const volatile int *x, unsigned n)
{
    U64 a = 0;
    for (int i = 0; i < (int)n; ++i) a += __builtin_abs(x[i]);
    return a;
}

KEEP U64 wrong_sign(const int *x, unsigned n)
{
    U64 a = 0;
    for (int i = 0; i < (int)n; ++i) {
        int v = x[i];
        a += (unsigned)(v < 7 ? -v : v);
    }
    return a;
}

KEEP U64 strided(const int *x, unsigned n)
{
    U64 a = 0;
    for (int i = 0; i < (int)n; ++i) a += __builtin_abs(x[2*i]);
    return a;
}

int main(void)
{
    int data[540];
    for (int i = 0; i < 540; ++i)
        data[i] = (int)((91739u*i*i + 133u*i) % 200000001u) - 100000000;
    U64 got[5], expected[5] = {17, 1, 999, 0, 0};
    const volatile int *x = data + 5;
    for (int n = 0; n <= 513; ++n) {
        if (n != 0) {
            int i = n - 1;
            INPUTS;
            expected[0] += MAG(a);
            expected[1] += MAG(w);
            expected[2] += MAG(u);
            expected[3] += MAG(v);
            expected[4] += MAG(z);
        }
        differences(data + 5, n, got);
        for (int k = 0; k < 5; ++k)
            if (got[k] != expected[k]) return 1;
        U64 full;
        unsigned both = combined(data + 5, n, ~0u - 5u, &full);
        if (full != expected[2] - 999 || both != (unsigned)(expected[1] - 1) + (~0u - 5u)) return 2;
    }
    U64 a[7], b[7];
    for (unsigned width = 0; width < 75; ++width)
        for (unsigned first = 0; first < 9; ++first) {
            unsigned stop = first + 7 * width;
            if (wide(data, first, width, 7, a) != stop) return 3;
            if (narrow(data, first, width, 7, b) != stop) return 4;
            for (unsigned row = 0; row < 7; ++row) {
                const volatile int *p = data + first + row * width;
                U64 sum = 0;
                for (unsigned j = 0; j < width; ++j) sum += __builtin_abs(p[j]);
                if (a[row] != sum || b[row] != (unsigned)sum) return 5;
            }
        }
    puts("ok");
    return 0;
}
