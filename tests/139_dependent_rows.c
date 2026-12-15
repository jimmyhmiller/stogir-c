// A result can supply a later column with one input. Exercise all
// seven forward distances within a group and every possible tail.
// Short strides and self-dependences need the original access order.
extern int printf(const char *, ...);
typedef unsigned U;
typedef unsigned char Byte;
#define KEEP static __attribute__((noinline))

KEEP void fresh(U *dst, const U *a, const U *b, U n, U p, U stride)
{
    for (U j = 0; j < n; ++j) {
        dst[j] = 73;
        for (U k = 0; k < p; ++k)
            dst[j] += a[k] * b[k*stride+j];
    }
}

KEEP void update(U *dst, const U *a, const U *b, U n, U p, U stride)
{
    for (U j = 0; j < n; ++j)
        for (U k = 0; k < p; ++k)
            dst[j] += b[j+stride*k] * a[k];
}

KEEP void local(U *dst, const U *a, const U *b, int n, int p, int stride)
{
    for (int j = 0; j < n; ++j) {
        U sum = 9;
        for (int k = 0; k < p; ++k)
            sum += a[k] * b[k*stride+j];
        dst[j] = sum;
    }
}

// Unaligned partial-word overlap must not be rounded to a whole lane.
KEEP void bytes(Byte *dst, const U *a, const Byte *b, U n, U p, U stride)
{
    for (U j = 0; j < n; ++j) {
        U sum = 0;
        for (U k = 0; k < p; ++k) {
            U word;
            __builtin_memcpy(&word, b + sizeof word * (k*stride+j), sizeof word);
            sum += word * a[k];
        }
        __builtin_memcpy(dst + sizeof sum * j, &sum, sizeof sum);
    }
}

int main(void)
{
    static const U strides[] = {0, 1, 7, 8, 9, 16, 29, 37};
    U v[640], h = 13;
    Byte raw[2304];
    for (U n = 0; n <= 35; ++n) {
        for (U p = 0; p <= 13; ++p) {
            U stride = strides[(p+n) % 8];
            for (U k = 0; k <= p; ++k) {
                for (int d = -1; d <= 9; ++d) {
                    for (U i = 0; i < 640; ++i)
                        v[i] = (i + h) * 0x9e3779b9u + n;
                    U *b = v + 16, *a = v + 600, *dst = b + k*stride + d;
                    fresh(dst, a, b, n, p, stride);
                    update(dst, a, b, n, p, stride);
                    local(dst, a, b, n, p, stride);
                    // The other input can overlap the output as well.
                    fresh(dst, dst+1, b, n, p, stride);
                    for (U i = 0; i < 640; ++i) h = h*37 + v[i];
                }
            }
            for (U i = 0; i < sizeof raw; ++i) raw[i] = (i+h)*23;
            for (U d = 0; d <= 32; ++d)
                bytes(raw + (p/2)*stride*4 + d, v + 600, raw, n, p, stride);
            for (U i = 0; i < sizeof raw; ++i) h = h*31 + raw[i];
        }
    }
    printf("%u\n", h);
    return 0;
}
