#include <stdio.h>

#define KEEP static __attribute__((noinline))

/* A literal back edge must still test and consume the next byte.
   Include a state outside the table, an early exit and a sparse case. */
KEEP unsigned scan(const unsigned char *p, unsigned state, unsigned *visits)
{
    const unsigned char *start = p;
    unsigned c;
    while ((c = *p) && state != 3) {
        if (c == 255) break;
        p++;
        switch (state) {
        case 0: visits[0]++; state = c & 1 ? 1 : 6; break;
        case 1: visits[1]++; state = c < 9 ? 4 : 2; break;
        case 2: visits[2]++; state = 5; break;
        case 3: visits[3]++; state = 0; break;
        case 4: visits[4]++; state = 7; break;
        case 5: visits[5]++; state = 3; break;
        case 6: visits[6]++; state = 4; break;
        case 7: visits[7]++; state = 9; break;
        case 9: visits[9]++; state = c == 1 ? 8 : 17; break;
        default: visits[8]++; state = 0; break;
        }
    }
    return c + 256 * (state + 32 * (p - start));
}

/* The exit need not be at either end of a complete masked switch.
   In the default case of the second function the full value matters. */
KEEP unsigned small(const unsigned char *p, unsigned v)
{
    for (;;) switch (*p++ & 3) {
    case 0: v += 19; continue;
    case 1: v ^= v << 9; continue;
    case 2: return v;
    case 3: v *= 5; continue;
    }
}

KEEP unsigned sparse(const int *p, unsigned v)
{
    for (;;) switch (*p++) {
    case -4: v *= 7; continue;
    case -3: v -= 11; continue;
    case -1: v += 13; continue;
    case  0: v++; continue;
    case  1: v >>= 1; continue;
    case  2: v <<= 1; continue;
    case  3: v ^= 3; continue;
    case  4: return v;
    default: v ^= (unsigned)p[-1]; continue;
    }
}

KEEP unsigned large(const unsigned char *p, unsigned v)
{
    for (;;) switch (*p++ & 15) {
    case 0: v++; continue;
    case 1: v ^= 13; continue;
    case 2: v *= 5; continue;
    case 3: v >>= 4; continue;
    case 4: v += 7; continue;
    case 5: return v;
    case 6: v <<= 3; continue;
    case 7: v *= 9; continue;
    case 8: v -= 9; continue;
    case 9: v *= 3; continue;
    case 10: v ^= 10; continue;
    case 11: v *= 17; continue;
    case 12: v += 12; continue;
    case 13: v ^= 0x88; continue;
    case 14: v *= 13; continue;
    case 15: v >>= 1; continue;
    }
}

int main(void)
{
    unsigned char data[257];
    unsigned visits[10] = {0}, v = 199;
    const int keys[] = {8, -4, -3, -2, 1, -1, 2, 3, 0, -5, -4, 65536, 4};
    for (int i = 0; i < 256; ++i) data[i] = (unsigned char)(i * 29 + 1);
    data[256] = 0;
    for (int i = 0; i <= 256; ++i)
        for (unsigned s = 0; s < 14; ++s)
            v = v * 11 + scan(data + i, s, visits);
    for (int i = 0; i < 10; ++i) printf("%u ", visits[i]);
    for (int i = 0; i < 240; ++i) {
        v = small(data + i, v);
        v = large(data + i, v);
        v = sparse(keys + i % 13, v);
    }
    printf("%u\n", v);
}
