// Only padding shared by all alternatives of a union may be cleared.
#include <stddef.h>
#include <string.h>

struct item { unsigned char a; unsigned b; unsigned char c; };
union both { struct item object; unsigned char bytes[3]; };
struct bits { unsigned low:3, :2, high:3; };
struct packet { unsigned char header; struct item r[4]; union both u; };

static int check(struct item *v) {
    unsigned char *p = (unsigned char *)v;
    for (unsigned i = 0; i < sizeof *v; i++) {
        int data = i == 0 || (i >= offsetof(struct item, b) && i <= offsetof(struct item, c));
        if (p[i] != (data ? 255 : 0)) return 0;
    }
    return 1;
}

static int variable(int n) {
    struct item a[n];
    memset(a, 255, sizeof a);
    __builtin_clear_padding(&a);
    for (int i = 0; i < n; i++) if (!check(&a[i])) return 1;
    return 0;
}

int main(void) {
    struct packet p;
    memset(&p, 255, sizeof p);
    struct packet *addr = &p;
    __builtin_clear_padding(addr++);
    if (addr != &p + 1 || p.header != 255) return 1;
    for (int i = 0; i < 4; i++) if (!check(&p.r[i])) return 2;
    for (int i = 0; i < 3; i++) if (p.u.bytes[i] != 255) return 3;
    if (((unsigned char *)&p.u)[3] != 0 || p.u.object.b != ~0u) return 4;
    struct bits b;
    memset(&b, 255, sizeof b);
    __builtin_clear_padding(&b);
    if (b.low != 7 || b.high != 7 || *(unsigned char *)&b != 0xe7) return 5;
    for (int i = 1; i < sizeof b; i++) if (((unsigned char *)&b)[i]) return 6;
    if (variable(12)) return 7;
    if (sizeof(long double) > 10) {
        long double x = 1.0L;
        unsigned char *s = (unsigned char *)&x;
        for (int i = 10; i < sizeof x; ++i) s[i] = 255;
        __builtin_clear_padding(&x);
        for (int i = 10; i < sizeof x; ++i) if (s[i]) return 8;
        if (x != 1.0L) return 9;
    }
    return 0;
}
