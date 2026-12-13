#include <stddef.h>

struct item {
    unsigned char tag;
    unsigned value;
    unsigned char data[3];
};

static __attribute__((noinline)) int filled(const volatile void *p, int size, int byte) {
    const volatile unsigned char *s = p;
    for (int i = 0; i < size; ++i)
        if (s[i] != byte) return 0;
    return 1;
}

static __attribute__((noinline)) int check(int n) {
    unsigned char c;
    unsigned long long bits;
    int x = 31;
    int count = n;
    unsigned char array[count++];
    struct item items[3];
    unsigned char y[64];
    __asm__ volatile("" : "+m"(c), "+m"(bits), "+m"(array), "+m"(items), "+m"(y));
    if (x != 31 || count != n+1 || c != FILL) return 1;
    if (!filled(&bits, sizeof bits, FILL)) return 2;
    if (!filled(array, n, FILL)) return 3;
    if (!filled(y, sizeof y, FILL)) return 4;
    for (int i = 0; i < 3; ++i) {
        struct item *p = &items[i];
        if (p->tag != FILL || !filled(&p->value, 4, FILL)) return 5;
        if (!filled(p->data, 3, FILL)) return 6;
        if (!filled((char *)p + 1, 3, 0) || !filled((char *)p + sizeof *p - 1, 1, 0))
            return 7;
    }
    return 0;
}

int main(void) {
    int ret = check(97);
    return ret ? ret : check(5);
}
