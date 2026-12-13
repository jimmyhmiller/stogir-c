// Exercise actual object bytes as well as reads, writes and update results.
#define BIG __attribute__((scalar_storage_order("big-endian")))
#define PACK __attribute__((packed))
struct PACK native { unsigned short x; };
struct PACK BIG packet {
    unsigned a : 5;
    signed short b : 11;
    unsigned short ids[2][2];
    struct native nested;
    float weight;
    double bias;
};
static const struct packet init = { 21, -2, {{1, 0xabcd}, {0x3456, 0x789a}}, {0x1234}, 1.5f, -2.0 };
static const unsigned char expected[] = {
    0xaf,0xfe, 0,1,0xab,0xcd,0x34,0x56,0x78,0x9a, 0x34,0x12,
    0x3f,0xc0,0,0, 0xc0,0,0,0,0,0,0,0
};

struct PACK BIG cross { unsigned lo:4; unsigned long long data:64; int tail:4; };
static struct cross stream = { 9, 0x123456789abcdef0ULL, -3 };
static unsigned char stream_bytes[] = {0x91,0x23,0x45,0x67,0x89,0xab,0xcd,0xef,0x0d};
struct __attribute__((scalar_storage_order("little-endian"))) little { unsigned x; };

static __attribute__((noinline)) int check(struct packet *p) {
    if (p->a != 21 || p->b != -2 || p->ids[1][1] != 0x789a || p->nested.x != 0x1234) return 1;
    if (p->weight != 1.5f || p->bias != -2.0) return 2;
    if (++p->b != -1 || p->a++ != 21 || p->a != 22) return 3;
    if ((p->ids[0][1] += 2) != 0xabcf || p->ids[0][1] != 0xabcf) return 4;
    p->weight *= 2;
    p->bias += 3;
    unsigned char *raw = (unsigned char *)p;
    if (raw[0] != 0xb7 || raw[1] != 255 || raw[5] != 0xcf) return 5;
    if (raw[12] != 0x40 || raw[13] != 0x40 || raw[16] != 0x3f || raw[17] != 0xf0) return 6;
    return 0;
}

static int differs(const void *data, const unsigned char *bytes, unsigned n) {
    const volatile unsigned char *p = data;
    for (unsigned i = 0; i < n; i++) if (p[i] != bytes[i]) return 1;
    return 0;
}

int main(void) {
    if (sizeof init != sizeof expected || differs((const void *)&init, expected, sizeof init)) return 10;
    struct packet local = { .b = -2, .a = 21, .ids[0][0] = 1, .ids[0][1] = 0xabcd,
        .ids[1] = {0x3456,0x789a}, .nested.x = 0x1234, .weight = 1.5f, .bias = -2.0 };
    if (differs((const void *)&local, expected, sizeof local)) return 11;
    if (sizeof stream != 9 || differs((const void *)&stream, stream_bytes, 9)) return 12;
    if (stream.data != 0x123456789abcdef0ULL || stream.tail != -3) return 13;
    stream.data ^= ~0ULL;
    if (stream.data != 0xedcba9876543210fULL || stream.lo != 9 || stream.tail != -3) return 14;
    struct little l = {0x12345678};
    if (*(unsigned char *)&l != 0x78) return 15;
#if __SIZEOF_POINTER__ == 8
    struct BIG wide { unsigned __int128 data:124; unsigned __int128 n:4; } r = {1, 7};
    unsigned char *bytes = (unsigned char *)&r;
    if (bytes[15] != 0x17) return 16;
    unsigned __int128 v = (unsigned __int128)0xfedcba987654321ULL << 64 | 0xdeadbeefULL;
    r.data = v;
    if (r.data != v || r.n != 7 || bytes[0] != 0xfe || bytes[15] != 0xf7) return 17;
#endif
    struct PACK BIG holes { unsigned x:1, :3, y:1, :2, z:1; };
    struct holes h = {1, 1, 1};
    __builtin_memset(&h, 255, sizeof h);
    __builtin_clear_padding(&h);
    if (*(unsigned char *)&h != 0x89 || h.x != 1 || h.y != 1 || h.z != 1) return 18;
    union { struct holes h; struct PACK BIG { unsigned x:2, :6; } b; } u;
    __builtin_memset(&u, 255, sizeof u);
    __builtin_clear_padding(&u);
    if (*(unsigned char *)&u != 0xc9) return 19;
    return check(&local);
}
