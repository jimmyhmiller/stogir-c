/* Inlining can expose a small trip count. Keep the initializer, loop
   exit value, and changes to the bound made from the body. */
#define FORCE static inline __attribute__((always_inline))
#define KEEP static __attribute__((noinline))

FORCE void step(unsigned *value, int i) {
    *value = *value * 17 + i;
}

FORCE unsigned run(int limit) {
    unsigned v = 0;
    int i;
    for (i = 2; i < limit; ++i) step(&v, i);
    return v + i;
}

KEEP void shorten(int *limit) { *limit = 4; }
FORCE int escaped(int limit) {
    int i;
    for (i = 1; i < limit; ++i) shorten(&limit);
    return i;
}

FORCE int changed(int limit) {
    int i;
    for (i = 1; i < limit; ++i) --limit;
    return i;
}

/* A bounded increment does not constrain the parameter if some other
   write, another caller, or an entry via a label can supply a negative. */
KEEP int negative(int n) { return n < 0; }
KEEP int outside(int n) { return n < 0 || n > 4; }
KEEP int early(int n) { return n < 0; }
KEEP int after(int n) { return n == 4; }
KEEP int written(int n) { return n < 0; }
KEEP void invalidate(int *p) { *p = -9; }

int main(void) {
    unsigned ref = 0;
    for (int i = 2; i < 7; ++i) ref = ref * 17 + i;
    if (run(7) != ref + 7 || run(1) != 2 || run(2) != 2) return 1;
    if (escaped(7) != 4 || changed(4) != 3) return 2;

    int i;
    for (i = 1; i < 4u; ++i) {
        if (negative(i) || after(i)) return 3;
    }
    if (!after(i)) return 4;
    if (!negative(-1)) return 5;
    int k;
    for (k = 1; k < 4u; ++k) {
        if (outside(k)) return 6;
    }
    invalidate(&k);
    if (!outside(k)) return 7;

    int j = -2;
    goto inside;
    for (j = 0; j < 3; ++j) {
    inside:
        if (!early(j)) return 8;
        break;
    }
    int m;
    for (m = 0; m < 4; ++m) {
        m = -1;
        if (!written(m)) return 9;
        break;
    }
    return 0;
}
