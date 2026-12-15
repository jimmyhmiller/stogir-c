// Eight 16-bit inputs widen to two groups of four words. Cover both
// halves, unequal row lengths, unaligned streams and every tail size.
extern int printf(const char *, ...);
#define KEEP static __attribute__((noinline))
typedef unsigned U;
typedef unsigned short H;
typedef short S;

KEEP void signed_terms(U *out, const S *factor, const S *in, U cols, U n)
{
    for (U j = 0; j < cols; ++j) {
        out[j] = 23;
        for (U k = 0; k < n; ++k)
            out[j] += factor[k] * in[k*cols+j];
    }
}

KEEP void unsigned_terms(U *out, const H *factor, const H *in, U cols, U n)
{
    for (U j = 0; j < cols; ++j) {
        out[j] = 0;
        for (U k = 0; k < n; ++k)
            out[j] -= (U)factor[k] * in[k*cols+j];
    }
}

KEEP void filtered(U *out, const S *factor, const S *in, U cols, U n)
{
    for (U j = 0; j < cols; ++j) {
        out[j] = 0;
        for (U k = 0; k < n; ++k) {
            int x = factor[k] * in[k*cols+j];
            out[j] += ((x >> 3) & 255) * ((x >> 8) & 63);
        }
    }
}

KEEP void words(U *out, const U *factor, const U *in, U cols, U n)
{
    for (U j = 0; j < cols; ++j) {
        out[j] = 0x80000002u;
        for (U k = 0; k < n; ++k)
            out[j] = (out[j] << 3) ^ (factor[k] | in[k*cols+j]);
    }
}

// The previous output is an input to the next one, including the
// first lane of a final group that overlaps its predecessor.
KEEP void neighbor(U *out, const U *in, U cols, U n)
{
    for (U j = 1; j <= cols; ++j) {
        out[j] = 0;
        for (U k = 0; k < n; ++k)
            out[j] += out[j-1] + in[k*cols+j-1];
    }
}

KEEP U hash(U h, const U *out)
{
    for (U i = 0; i < 48; ++i) h = 37*h + out[i];
    return h;
}

int main(void)
{
    U h = 313, dst[48], w[640];
    H u[640];
    S s[640];
    for (U i = 0; i < 640; ++i) {
        w[i] = (i * 313 + 37) * (i + 17) ^ 0x8075abcd;
        u[i] = (H)w[i];
        s[i] = (S)((int)u[i] - 32768);
    }
    s[1] = s[2] = -32768;
    u[1] = u[2] = 65535;
    for (U cols = 0; cols <= 35; ++cols)
        for (U n = 0; n <= 17; ++n) {
            for (U i = 0; i < 48; ++i) dst[i] = 0xface0000 + i;
            U *out = dst + (cols % 3);
            signed_terms(out, s + 1, s + 2, cols, n);
            h = hash(h, dst);
            unsigned_terms(out, u + 1, u + 2, cols, n);
            h = hash(h, dst);
            filtered(out, s, s + 3, cols, n);
            h = hash(h, dst);
            words(out, w + 1, w + 19, cols, n);
            h = hash(h, dst);
            neighbor(out, w + 1, cols, n);
            h = hash(h, dst);
        }
    printf("%u\n", h);
}
