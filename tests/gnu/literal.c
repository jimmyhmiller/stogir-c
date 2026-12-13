// Integer views of partially initialized objects are used by build-time
// layout assertions. Exercise a byte at the far end of a wider load.
typedef unsigned long long word;
struct header {
    unsigned block;
    unsigned short flags;
    union {
        struct { unsigned char kind, code; } __attribute__((packed));
        unsigned short count;
    } __attribute__((packed));
};
struct bits { unsigned a:4, b:12, c:16; };
extern void unexpected_layout(void);

static int verify(void)
{
    const word data = *(word *)&(struct header){ .code = 1 << 7 };
    const unsigned bits = *(unsigned *)&(struct bits){ .b = 0x987, .c = 0x1234 };
#ifdef __OPTIMIZE__
    if (__builtin_constant_p(data) ? data != 1ULL << 63 : 0)
        unexpected_layout();
    if (__builtin_constant_p(bits) && bits != 0x12349870U)
        unexpected_layout();
#endif
    return data != 1ULL << 63 || bits != 0x12349870U;
}

int main(int argc, char **argv)
{
    if (verify()) return 1;
    int n = argc;
    word value = *(word *)&(struct header){ .code = (unsigned char)n++ };
    if (n != argc + 1 || value != (word)(unsigned char)argc << 56) return 2;
    const unsigned char second = ((unsigned char *)&(struct header){ .count = 0xf102 })[7];
    if (second != 0xf1) return 3;
    return 0;
}
