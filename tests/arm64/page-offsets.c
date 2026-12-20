// A symbol's low address bits may be folded into a load or a store.
// The direct ELF and GNU assembler routes must agree on scaling and
// on the extension performed by each load.
static volatile signed char a;
static volatile short b;
static volatile int c;
static volatile long d;
static volatile unsigned char e;
static volatile unsigned short f;
static volatile unsigned g;
static volatile float h;
static volatile double j;
static volatile long slots[3];

__attribute__((noinline)) static void write_all(long x, double y)
{
    a = x;
    b = x;
    c = x;
    d = x;
    e = x;
    f = x;
    g = x;
    h = y;
    j = y;
    slots[2] = x;
}

__attribute__((noinline)) static long signed_sum(void) { return (long)a + b + c; }
__attribute__((noinline)) static int promoted_sum(void) { return a + b; }
__attribute__((noinline)) static unsigned long unsigned_sum(void) { return (unsigned long)e + f + g; }
__attribute__((noinline)) static volatile long *address(void) { return &slots[2]; }

int main(void)
{
    write_all(-37, 13.25);
    if (signed_sum() != -111 || promoted_sum() != -74) return 1;
    if (unsigned_sum() != 219UL + 65499UL + 4294967259UL) return 2;
    if (d != -37 || *address() != -37 || slots[1] != 0) return 3;
    if (h != 13.25f || j != 13.25) return 4;
    write_all(0, -7.5);
    if (signed_sum() || promoted_sum() || unsigned_sum() || d || slots[2]) return 5;
    return h != -7.5f || j != -7.5;
}
