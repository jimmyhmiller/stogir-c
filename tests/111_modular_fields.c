// Reusing bits of a narrower store requires both a covering mask and
// proof that every intervening write leaves those bytes alone.
extern int printf(const char *, ...);
#define KEEP static __attribute__((noinline))

struct record {
    unsigned next : 26;
    unsigned flags : 6;
    unsigned value;
};

KEEP unsigned update(struct record *r, long i, unsigned flags, unsigned next)
{
    r[i].flags = flags;
    r[1].value |= next >> 31;
    r[i].next = next;
    return r[i].flags + r[i].value;
}

KEEP unsigned indexed(unsigned char *p, long i, long j, unsigned x)
{
    unsigned char *q = p + 8 * i;
    unsigned char *t = p + 16 * j;
    q[3] = x;
    t[11] = x + 1; // May alias.
    t[-7] = x + 2;
    unsigned a = q[3];
    q[3] = x >> 12;
    t[5] = x >> 5; // Disjoint, even for negative subscripts.
    return a + 257u * q[3];
}

KEEP unsigned crossing(unsigned char *p, long i, long j, unsigned x)
{
    unsigned char *q = p + 8 * i;
    unsigned char *t = p + 16 * j;
    q[0] = x;
    q[1] = x + 1;
    q[2] = x + 2;
    // Starts in the preceding record, overlaps three bytes of this one.
    __builtin_memcpy(t - 1, &x, 4);
    return q[0] + 257u * q[1] + 65539u * q[2];
}

KEEP unsigned masked(unsigned *p, long i, unsigned char *other, unsigned x)
{
    unsigned char *q = (unsigned char *)(p + 2 * i);
    q[3] = x;
    *other = x >> 8;
    return p[2 * i] & 0xf0000000u;
}

KEEP unsigned extra(unsigned *p, long i, unsigned x, int full)
{
    unsigned char *q = (unsigned char *)(p + 2 * i);
    q[3] = x;
    unsigned v = p[2 * i];
    return (v & 0xfe000000u) ^ (full ? v : (v & 0xff800000u));
}

int main(void)
{
    struct record r[17] = {0};
    unsigned char data[320] = {0};
    unsigned words[36] = {0};
    unsigned h = 23;
    for (int i = -8; i <= 8; ++i) {
        for (int j = -8; j <= 8; ++j) {
            h = 1664525u * h + 1013904223;
            h ^= update(r + 8, i, h >> 17, h);
            h += indexed(data + 160, i, j, h);
            h ^= crossing(data + 160, i, j, h);
            words[16 + 2 * i] = h;
            h += masked(words + 16, i, (unsigned char *)&words[16 + 2 * j] + 3, h);
            h ^= extra(words + 16, i, h, j & 1);
        }
    }
    for (int k = 0; k < 17; ++k) h = h * 17 + r[k].next + r[k].flags + r[k].value;
    for (int k = 0; k < 320; ++k) h = h * 17 + data[k];
    printf("%u\n", h);
}
