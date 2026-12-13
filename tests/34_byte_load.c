#include <stdint.h>
#include <stdio.h>

static unsigned short be16(const unsigned char *p) {
    return (p[2] << 8) | p[3];
}

static uint32_t le32(const unsigned char *p, unsigned i) {
    return ((uint32_t)p[i*4+2] << 16) | p[i*4]
         | ((uint32_t)p[i*4+3] << 24) | ((uint32_t)p[i*4+1] << 8);
}

static uint64_t be64(const unsigned char *p) {
    return ((uint64_t)p[0] << 56) | ((uint64_t)p[1] << 48)
         | ((uint64_t)p[2] << 40) | ((uint64_t)p[3] << 32)
         | ((uint64_t)p[4] << 24) | ((uint64_t)p[5] << 16)
         | ((uint64_t)p[6] <<  8) | p[7];
}

/* Binary record formats also use signed, non-power-of-two fields. */
static int be24(const unsigned char *p) {
    return 65536 * (signed char)p[0] | p[1] << 8 | p[2];
}

static int le16(const unsigned char *p) {
    return p[0] | (signed char)p[1] * 256;
}

static unsigned be32off(const unsigned char *p) {
    return ((unsigned)(p + 1)[0] << 24) | ((p + 1)[1] << 16)
         | ((p + 1)[2] << 8) | (p + 1)[3];
}

static int middle(const unsigned char *p) {
    /* Sign bits extending over the next byte must not be dropped. */
    return (p[2] << 16) | 256 * (signed char)p[0] | p[1];
}

static int calls;
static const unsigned char *data(const unsigned char *p) {
    calls++;
    return p;
}

static unsigned mixed(int v) {
    /* The arithmetic shift must retain the sign bits. */
    return (v >> 5) | ((unsigned)v << 27);
}

struct block { const unsigned char *a, *b; };
#define GET2(x) ((x)[0] << 8 | (x)[1])
static int at(const struct block *p, int i) {
    return GET2(&p->a[2*i]);
}
static int other(const struct block *p, int i) {
    return ((p->a + 2*i)[0] << 8) | (p->b + 2*i)[1];
}
static int different(const struct block *p, int i, int j) {
    return (p->a[2*i] << 8) | p->a[2*j+1];
}

int main(void) {
    unsigned char buf[] = { 0, 0xe3, 0x45, 0x12, 0xf5, 0x85, 0xaf, 0x9b, 0xea };
    const unsigned char *p = buf + 1;
    const volatile unsigned char *v = p;
    printf("%x %x %x %llx\n", be16(p), le32(p, 0), le32(p, 0x40000001u),
           (unsigned long long)be64(p));
    unsigned val = (data(p)[0] << 8) | data(p)[1];
    printf("%x %d %x %x %x %x\n", val, calls, (p[1] << 8) | p[3],
           (v[0] << 8) | v[1], (p[2] << 8) | p[2], mixed(-127));
    printf("%d %d %d %d %x %d\n", be24(p), be24(p+1), le16(p), le16(p+2),
           be32off(p), middle(p));
    struct block b = { p, p+1 };
    printf("%x %x %x\n", at(&b, 1), other(&b, 1), different(&b, 1, 2));
    unsigned i = 0;
    unsigned once = (data(b.a + 2*i)[0] << 8) | data(b.a + 2*i)[1];
    printf("%x %d\n", once, calls);
    return 0;
}
