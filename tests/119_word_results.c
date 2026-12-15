// Word arithmetic clears the high half, but a change of signedness
// or a partial write need not do so. Observe all 64 bits of results.
extern int printf(const char *, ...);
#define KEEP static __attribute__((noinline))
typedef unsigned long Wide;

KEEP Wide fields(unsigned x, Wide y)
{
    return (x & y) + (x & 0x80000001UL) + ((Wide)x & 0xffffffff7ffffffeUL);
}
KEEP Wide masked(Wide x, unsigned y)
{
    return (x & (Wide)y) ^ (x >> 7);
}
KEEP Wide choice(Wide x, unsigned y, int flag)
{
    return (unsigned)(flag ? x : y);
}
KEEP Wide after_word(unsigned x, unsigned y)
{
    return (Wide)(x + 19) + (Wide)(x * y) + (Wide)(~y);
}
KEEP Wide after_wide(Wide x, Wide y)
{
    Wide r = x + y;
    return (unsigned)r + (r >> 32);
}

// The less-than test can reuse the flags from the equality test
// with reversed inputs. Both signed and unsigned order matter.
#define ORDER(name, T)                                          \
    KEEP int name(const T *p, unsigned a, unsigned b)            \
    {                                                           \
        if (p[a] != p[b]) return p[a] > p[b];                   \
        if (p[a + 1] != p[b + 1]) return p[a + 1] > p[b + 1];   \
        return p[a + 2] > p[b + 2];                             \
    }
ORDER(bytes, unsigned char)
ORDER(words, int)

int main(void)
{
    static const Wide bits[] = {
        0, 1, 17, 0x7fffffff, 0x80000000, 0xffffffff, 0x100000000UL,
        0x8000000000000000UL, 0x80000000ffffffffUL, ~0UL
    };
    unsigned char b[130];
    int w[130];
    Wide h = 1;
    for (unsigned i = 0; i < 130; ++i) {
        b[i] = i % 4 ? (i % 4) * 83 : i;
        w[i] = (int)(i % 4 ? bits[i % 4 + 1] : i * 0x7610312u);
    }
    for (unsigned i = 0; i < 128; ++i) {
        for (unsigned j = 0; j < 128; ++j) {
            Wide x = bits[i % 10], y = bits[j % 10];
            h = h * 37 + fields(x, y) + masked(x, y);
            h = h * 37 + choice(x, y, (i + j) & 1);
            h = h * 37 + after_word(x, y) + after_wide(x, y);
            h = h * 37 + 2 * bytes(b, i, j) + words(w, i, j);
        }
    }
    printf("%lu\n", h);
}
