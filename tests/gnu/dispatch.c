// Repeated dispatches share a table, including duplicate targets. Keep
// the table local to the function even if its ELF symbol is preemptible.
#define NEXT() goto *targets[*pc++]
#define HANDLER(n) L##n: state = state * (2u * n + 3) + n; pc += (n & 1); NEXT()

__attribute__((noinline))
unsigned interpret(const unsigned char *volatile pc, unsigned state) {
    static const void *const targets[] = {
        &&end, &&L1, &&L2, &&L3, &&L4, &&L5, &&L6, &&L7,
        &&L8, &&L9, &&L10, &&L11, &&L12, &&L13, &&L14, &&L7
    };
    NEXT();
    HANDLER(1); HANDLER(2); HANDLER(3); HANDLER(4);
    HANDLER(5); HANDLER(6); HANDLER(7); HANDLER(8);
    HANDLER(9); HANDLER(10); HANDLER(11); HANDLER(12);
    HANDLER(13); HANDLER(14);
end:
    return state;
}

// Two separate switches in one function exercise distinct table offsets,
// the bounds check, and the default case.
#define CASE(n, bias) case n: state = state * (2u * (n) + 5) + (n) + bias; break
#define EIGHT(n, bias) \
    CASE(n, bias); CASE(n+1, bias); CASE(n+2, bias); CASE(n+3, bias); \
    CASE(n+4, bias); CASE(n+5, bias); CASE(n+6, bias); CASE(n+7, bias)
#define SWITCH(x, bias) switch (x) { \
    EIGHT(0, bias); EIGHT(8, bias); EIGHT(16, bias); EIGHT(24, bias); \
    EIGHT(32, bias); default: state ^= 17; break; \
}

__attribute__((noinline))
unsigned two_switches(const unsigned char *pc, unsigned state) {
    for (unsigned i = 0; i < 96; i += 2) {
        SWITCH(pc[i], 10);
        SWITCH(pc[i + 1], 20);
    }
    return state;
}

int main(void) {
    unsigned char code[515];
    unsigned used = 0;
    unsigned expected = 11;
    for (unsigned i = 0; i < 257; ++i) {
        unsigned op = 1 + (i * 7) % 15;
        code[used++] = op;
        if (op == 15) op = 7;
        if (op & 1) code[used++] = 0;
        expected = expected * (2 * op + 3) + op;
    }
    code[used] = 0;
    if (interpret(code, 11) != expected) return 1;
    if (interpret(code + used, 23) != 23) return 2;
    expected = 99;
    for (unsigned i = 0; i < 96; ++i) {
        unsigned op = (i * 13) % 47;
        code[i] = op;
        if (op < 40) expected = expected * (2 * op + 5) + op + (i & 1 ? 20 : 10);
        else expected ^= 17;
    }
    return two_switches(code, 99) != expected;
}
