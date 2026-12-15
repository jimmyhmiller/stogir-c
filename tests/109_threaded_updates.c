// A computed goto can share the fetch when every handler loads from
// the same address. Keep values used after the exit and exercise a
// second dispatch where one operation skips an extra byte.
extern int printf(const char *, ...);
#define KEEP static __attribute__((noinline))
#define FETCH() goto *table[*p++ & 7]
#define BODY(STEP) \
    static void *const table[] = {&&a, &&b, &&c, &&d, &&e, &&f, &&g, &&done}; \
    const unsigned char *p = start; \
    FETCH(); \
    a: x += 17; FETCH(); \
    b: x ^= x >> 3; FETCH(); \
    c: x = x * 5 + 3; FETCH(); \
    d: x += (unsigned)(p - start); FETCH(); \
    e: x -= 33; FETCH(); \
    f: x *= 9; STEP; FETCH(); \
    g: x ^= x << 7; FETCH(); \
    done: return x + (unsigned)(p - start)

KEEP unsigned regular(const unsigned char *start, unsigned x)
{
    BODY((void)0);
}

KEEP unsigned variable(const unsigned char *start, unsigned x)
{
    BODY(++p);
}

int main(void)
{
    unsigned char code[513];
    unsigned seed = 23;
    code[511] = code[512] = 255;
    for (int i = 0; i < 511; ++i) {
        seed = seed * 1103515245u + 12345;
        code[i] = (unsigned char)((seed >> 14) & 248) | ((seed >> 22) % 7);
    }
    for (int i = 0; i < 512; ++i) {
        seed = regular(code + i, seed);
        seed = variable(code + i, seed);
    }
    printf("%u\n", seed);
}
