#include <stdio.h>
#define KEEP __attribute__((noinline))
#define ROL(x, n) ((x) << (n) | (x) >> (sizeof(x) * 8 - (n)))

KEEP unsigned fixed32(unsigned x) { return ROL(x, 13); }
KEEP unsigned long fixed_long(unsigned long x) { return ROL(x, 19); }
KEEP unsigned variable32(unsigned x, unsigned n) { return ROL(x, n); }
KEEP unsigned masked32(unsigned x, unsigned n) {
    return (x << (n & 31)) | (x >> (-n & 31));
}
KEEP unsigned long long masked64(unsigned long long x, unsigned n) {
    return (x >> (n & 63)) | (x << ((64 - n) & 63));
}
KEEP unsigned sum32(unsigned x, unsigned y) { return ROL(x + y, 17); }
KEEP unsigned from_ptr(const unsigned *p) { return ROL(*p, 17); }
KEEP unsigned observe_twice(const volatile unsigned *p) { return ROL(*p, 17); }
KEEP unsigned signed_right(int x) { return ((unsigned)x << 13) | (x >> 19); }
KEEP unsigned unequal(unsigned x) { return (x << 12) | (x >> 19); }
KEEP unsigned narrow_count(unsigned x, unsigned n) {
    return (x << ((_Bool)n & 31)) | (x >> (-n & 31));
}
KEEP unsigned different(unsigned x, unsigned y) {
    return (x << 13) | (y >> 19);
}
KEEP unsigned side_effect(unsigned x, unsigned *count) {
    return (x << 13) | (x >> ((*count)++, 32 - 13));
}

int main(void) {
    unsigned count = 0;
    unsigned long long s = 0;
    for (unsigned i = 0; i < 128; ++i) {
        unsigned x = 0x81122334u * (i + 1);
        unsigned long long y = ((unsigned long long)x << 32) ^ 0x4321fffe1212ULL;
        s = 31337 * s + fixed32(x) + fixed_long((unsigned long)y);
        if (i > 0 && i < 32) s += variable32(x, i);
        s = s * 33 + masked32(x, i) + masked64(y, i);
        s ^= sum32(x, i) ^ from_ptr(&x) ^ observe_twice(&x);
        s += signed_right((int)x) ^ unequal(x) ^ narrow_count(x, i);
        s += different(x, (unsigned)y) ^ side_effect(x, &count);
    }
    printf("%llx %u\n", s, count);
    return count != 128;
}
