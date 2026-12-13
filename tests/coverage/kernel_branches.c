// A dense switch with a hole exercises kernel jump tables in .rodata.
__attribute__((noinline)) int dispatch(int op, int x)
{
    switch (op) {
    case 1: return x + 5;
    case 2: return x - 6;
    case 3: return x + 7;
    case 4: return x - 8;
    case 6: return x - 10;
    case 7: return x + 11;
    case 8: return x - 12;
    case 9: return x + 13;
    case 10: return x - 14;
    case 11: return x + 15;
    case 12: return x - 16;
    case 13: return x + 17;
    case 14: return x - 18;
    case 15: return x + 19;
    case 16: return x - 20;
    default: return 0;
    }
}

// Inlining two early errors creates a shared return before the stack
// frame. After copying the RET to its callers there may be no edges left.
__attribute__((noinline)) unsigned long calc(unsigned long *v)
{
    return v[0] * 2 + v[1];
}

static __attribute__((always_inline)) inline unsigned long
parse(unsigned long *v, unsigned long x, unsigned long y)
{
    if (y < 10) return -20;
    if (x < 6) return -20;
    unsigned long b[16];
    b[0] = x;
    b[1] = y;
    if (*v == 42) return -20;
    if (v[1] == 17) return -20;
    return calc(b) + 1;
}

__attribute__((noinline)) unsigned long
wrapper(unsigned long *v, unsigned long x, unsigned long y)
{
    return parse(v, x, y);
}

int main(void)
{
    unsigned long pair[] = { 9, 12 };
    if (wrapper(pair, 6, 10) != 23 || wrapper(pair, 5, 10) != -20UL ||
        wrapper(pair, 6, 9) != -20UL) return 2;
    pair[0] = 42;
    if (wrapper(pair, 6, 10) != -20UL) return 3;
    for (int i = -2; i <= 20; ++i) {
        int adjust = i + 4;
        if (!(i & 1)) adjust = -adjust;
        int expected = (i < 1 || i > 16 || i == 5) ? 0 : 73 + adjust;
        if (dispatch(i, 73) != expected) return 1;
    }
    return 0;
}
