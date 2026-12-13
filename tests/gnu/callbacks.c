// A captured GNU nested function has an ordinary function-pointer ABI.
// Exercise two live activations and a call through a sibling function.
typedef int (*callback)(int);

static __attribute__((noinline)) int apply(callback f, int x) {
    return f(x);
}

static int recursive(int n, callback parent) {
    int seen = n;
    int add(int x) { return seen += x; }
    int run(void) { return apply(add, 2); }
    callback saved = &add;
    if (parent) apply(parent, 5);
    if (n && recursive(n - 1, saved)) return 1;
    if (saved != add || seen != n + (n ? 5 : 0)) return 2;
    int before = seen;
    if (run() != before + 2) return 3;
    if (apply(saved, 3) != before + 5 || add(1) != before + 6) return 4;
    return 0;
}

struct record { long v[6]; };
typedef struct record (*wide_fn)(int, int, int, int, int, int, int, double, struct record);

static __attribute__((noinline)) struct record invoke(wide_fn f) {
    struct record init = {{10, 11, 12, 13, 14, 15}};
    return f(1, 2, 3, 4, 5, 6, 7, 8.0, init);
}

int main(void) {
    int rc = recursive(8, 0);
    if (rc) return rc;
    long z = 17;
    int t = 21;
    struct record wide(int a, int b, int c, int d, int e, int f, int g,
                       double x, struct record r) {
        r.v[0] += a + b + c + d + e + f + g;
        r.v[1] += (long)x;
        r.v[2] += z;
        r.v[5] += t++;
        return r;
    }
    struct record r = invoke(wide);
    if (r.v[0] != 38 || r.v[1] != 19 || r.v[2] != 29 || r.v[5] != 36 || t != 22) return 5;
    for (int i = 0; i < 10; ++i) {
        int offset = 4 * i;
        int adjust(int value) { return value + offset; }
        if (apply(adjust, i) != 5 * i) return 6;
    }
    return 0;
}
