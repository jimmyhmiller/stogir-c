// The short paths can return before a loop needs preserved registers.
// Use both operands again when unequal to test ordered comparisons on
// the same pair of byte or halfword loads.
extern int printf(const char *, ...);
#define KEEP static __attribute__((noinline))
typedef unsigned long U;

KEEP U scan(const unsigned char *a, const unsigned char *b, const short *s,
            unsigned i, unsigned j, unsigned n)
{
    if (a[i] != b[j]) return a[i] > b[j];
    if (s[i] != s[j]) return 2 + (s[i] < s[j]);
    if (a[i+1] != b[j+1]) return 4 + (b[j+1] < a[i+1]);
    if (!n) return 6;
    U x = i + 11, y = j + 19, z = n + 23, t = 7;
    do {
        x = x * 31 + a[i] + t;
        y = y * 37 + b[j] + x;
        z = z * 41 + (U)s[i] * s[j] + y;
        t = t * 43 + (x ^ z);
        if (a[i] == 255) return t + y;
        ++i;
        ++j;
    } while (--n);
    return x + y + z + t;
}

// A shared return is reachable from a loop and from a short path.
// Read stack arguments only when needed and let all values vary.
KEEP U mix(const unsigned char *a, unsigned n, U x, U y, U z, U t, U r, U k)
{
    if (n < 3) return x + y;
    U h = z;
    if (a[0]) {
        for (unsigned i = 1; i < n; ++i) {
            if (a[i] == 255) break;
            x += a[i] * k + z;
            y = (x + t) ^ (y + r);
            z += i + y;
            t = (t << 7) ^ z;
        }
        h = x ^ y ^ t;
    }
    return h + z;
}

int main(void)
{
    unsigned char a[128], b[128];
    short s[128];
    U h = 13;
    for (unsigned i = 0; i < 128; ++i) {
        a[i] = b[i] = i % 17 == 0 ? 255 : i % 13 == 0 ? 0 : i * 131;
        s[i] = (short)(i * 42907);
    }
    for (unsigned i = 0; i < 64; ++i)
        for (unsigned n = 0; n <= 64; ++n) {
            unsigned j = (i + n) % 64;
            b[j] = (n & 3) ? a[i] : (unsigned char)~a[i];
            h = h * 31 + scan(a, b, s, i, j, n);
            h = h * 31 + scan(a, a, s, i, i, n);
            h = h * 31 + mix(a + i, n, h, j, i + n, 3 * h, h ^ i, 5 * h);
        }
    printf("%lu\n", h);
}
