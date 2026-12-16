// Widen both halves of each input before multiplying. Unsigned
// differences must be nonnegative, even across the sign bit.
extern int printf(const char *, ...);
typedef unsigned U;
typedef unsigned long N;
typedef unsigned char B;
typedef signed char S;
#define KEEP static __attribute__((noinline))

KEEP U dot(const B *a, const B *b, N n, U sum)
{
    for (N i = 0; i < n; ++i) sum += a[i] * b[i];
    return sum;
}

KEEP U negative(const S *a, const S *b, U n, U sum)
{
    for (U i = 0; i < n; ++i) sum += a[i] * b[i];
    return sum;
}

KEEP U mixed(const S *a, const B *b, N n, U sum)
{
    for (N i = 0; i < n; ++i) sum += a[i] * b[i];
    return sum;
}

KEEP U total(const B *a, U n, U sum)
{
    for (U i = 0; i < n; ++i) sum += a[i];
    return sum;
}

KEEP U balance(const S *a, int n, U sum)
{
    for (int i = 0; i < n; ++i) sum += a[i];
    return sum;
}

KEEP U contrast(const B *a, const B *b, N n, U sum)
{
    for (N i = 0; i < n; ++i) sum += a[i] > b[i] ? a[i]-b[i] : b[i]-a[i];
    return sum;
}

KEEP U inverted(const B *a, const B *b, N n, U sum)
{
    for (N i = 0; i < n; ++i) sum += a[i] > b[i] ? b[i]-a[i] : a[i]-b[i];
    return sum;
}

KEEP void accumulate(B *d, const B *a, const B *b, U n)
{
    for (U i = 0; i < n; ++i) {
        U sum;
        __builtin_memcpy(&sum, d, sizeof sum);
        sum += a[i] * b[i];
        __builtin_memcpy(d, &sum, sizeof sum);
    }
}

int main(void)
{
    B v[224];
    S a[132], b[132];
    U h = 0xfffffffdu;
    for (U i = 0; i < 132; ++i) {
        a[i] = (int)((i * 191) & 255) - 128;
        b[i] = (int)((i * 171) & 255) - 128;
    }
    a[1] = b[1] = a[15] = b[15] = -128;
    for (U n = 0; n <= 131; ++n) {
        for (U i = 0; i < sizeof v; ++i) v[i] = (i + 17) * (n + 71);
        v[3] = v[66] = v[81] = 255;
        v[18] = 0;
        h = h * 37 + dot(v+3, v+66, n, h);
        h = h * 37 + negative(a, b, n, h);
        h = h * 37 + mixed(a, v+66, n, h);
        h = h * 37 + total(v+3, n, h);
        h = h * 37 + balance(b, (int)n, h);
        h = h * 37 + contrast(v+3, v+66, n, h);
        h = h * 37 + inverted(v+3, v+66, n, h);
        for (U pos = 0; pos <= 201; ++pos) {
            v[pos] = (B)h;
            accumulate(v+pos, v+3, v+66, n);
            for (U j = 0; j < sizeof(U); ++j) h = h * 31 + v[pos+j];
        }
    }
    printf("%u\n", h);
    return 0;
}
