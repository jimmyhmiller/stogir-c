// Nonzero addends on PC-relative loads and stores must survive object
// emission, file-scope assembly, and indirect references through the GOT.
#ifdef FILE_ASM
__asm__(".text");
#endif

struct fields {
    long guard;
    unsigned char tag;
    unsigned short count;
    int delta;
    long payload;
};
static volatile struct fields local = {13, 237, 65534, -53, 1729};
volatile struct fields global = {19, 254, 65533, -69, 1731};

__attribute__((noinline)) static long read_fields(void) {
    return local.tag + local.count + (long)local.delta + local.payload;
}

__attribute__((noinline)) static void write_fields(long x) {
    local.tag = x;
    local.count = x + 1;
    local.delta = -x;
    local.payload = 2 * x;
    global.tag = x + 2;
    global.count = x + 3;
    global.delta = 1 - x;
    global.payload = 5 * x;
}

int main(void) {
    if (read_fields() != 237 + 65534 - 53 + 1729) return 1;
    write_fields(512);
    if (read_fields() != 513 - 512 + 1024) return 2;
    if (local.guard != 13 || global.guard != 19) return 3;
    if (global.tag != 2 || global.count != 515) return 4;
    if (global.delta != -511 || global.payload != 2560) return 5;
    return 0;
}
