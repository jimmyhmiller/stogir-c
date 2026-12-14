#include <stdint.h>

typedef unsigned char byte;
typedef uint64_t U;
#define KEEP __attribute__((noinline))

KEEP U parse(const byte *p, const byte *end, U x) {
    while (p < end) x = x * 10 + (*p++ - '0');
    return x;
}

KEEP U hash(const byte *p, const byte *end, U x, const byte **after) {
    while (p < end) x = *p++ + x * 31;
    *after = p;
    return x;
}

KEEP U mix(const byte *p, const byte *end, U x) {
    while (p < end) x = x * 16777619 ^ *p++;
    return x;
}

// Only a strict upper bound gives the byte count end - p.
#define SUM(name, op) \
    KEEP U name(const byte *p, const byte *end) { \
        U x = 0; \
        while (p op end) x += *p++; \
        return x; \
    }
SUM(strict, <)
SUM(inclusive, <=)
SUM(until, !=)
SUM(equal, ==)
SUM(greater, >)
SUM(at_least, >=)

KEEP U both_ends(const byte *p, const byte *end) {
    U x = 0;
    while (p < end) x += *p++ + *--end;
    return x;
}

KEEP U conditional(const byte *p, const byte *end) {
    U x = 1;
    while (p < end) x = x & 1 ? x - 1 : x + *p++;
    return x;
}

int main(void) {
    byte data[272];
    for (unsigned i = 0; i < sizeof data; ++i)
        data[i] = (byte)(i * 37 + (i >> 2) + 0x95);
    for (unsigned k = 0; k < 16; ++k) {
        const byte *p = data + k, *after;
        U seed = ~(U)k, decimal = seed, poly = seed, mixed = seed, sum = 0;
        if (parse(p + 8, p, seed) != seed) return 1;
        if (equal(p, p) != *p || equal(p, p + 8)) return 2;
        if (greater(p, p + 8) || at_least(p, p + 8)) return 3;
        U expected = p[7];
        for (unsigned i = 0; i < 7; ++i) expected += p[i] & ~1u;
        if (conditional(p, p + 8) != expected) return 4;
        for (unsigned n = 0; n <= 256; ++n) {
            const byte *end = p + n;
            if (parse(p, end, seed) != decimal) return 5;
            if (hash(p, end, seed, &after) != poly || after != end) return 6;
            if (mix(p, end, seed) != mixed) return 7;
            if (strict(p, end) != sum || until(p, end) != sum) return 8;
            if (!(n & 1) && both_ends(p, end) != sum) return 9;
            if (n == 256) break;
            unsigned b = *end;
            decimal = decimal * 10 + b - 48;
            poly = poly * 31 + b;
            mixed = mixed * 16777619 ^ b;
            sum += b;
            if (inclusive(p, end) != sum) return 10;
        }
    }
    return 0;
}
