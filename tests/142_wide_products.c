// Carry out of a 32-bit lane is observable in a 64-bit result.
// A conversion after a multiply must preserve the narrower product.
extern int printf(const char *, ...);
#define KEEP static __attribute__((noinline))
typedef unsigned U;
typedef unsigned long long W;
typedef unsigned char B;

KEEP W wide(const U *a, const U *b, W n, W sum)
{
    for (W i = 0; i < n; ++i) sum += (W)a[i] * b[i];
    return sum;
}

KEEP W narrow(const U *a, const U *b, W n, W sum)
{
    for (W i = 0; i < n; ++i) sum += (W)(a[i] * b[i]);
    return sum;
}

KEEP W previous(const U *a, U n, W sum)
{
    W old = sum;
    for (U i = 0; i < n; ++i) {
        old = sum;
        sum += (W)a[i] * a[i];
    }
    return old ^ (sum * 37);
}

KEEP W total(const W *a, W n, W sum)
{
    for (W i = 0; i < n; ++i) sum += a[i];
    return sum;
}

KEEP W extend(const U *a, int n, W sum)
{
    for (int i = 0; i < n; ++i) sum += (W)a[i];
    return sum;
}

KEEP W signed_word(const int *a, const int *b, U n, W sum)
{
    for (U i = 0; i < n; ++i) sum += (long long)a[i] * b[i];
    return sum;
}

KEEP W signed_sum(const int *a, W n, W sum)
{
    for (W i = 0; i < n; ++i) sum += a[i];
    return sum;
}

KEEP W mixed(const int *a, const U *b, U n, W sum)
{
    for (U i = 0; i < n; ++i) sum += (long long)a[i] * b[i];
    return sum;
}

KEEP void accumulate(B *d, const B *a, const B *b, U n)
{
    for (U i = 0; i < n; ++i) {
        U x, y;
        W sum;
        __builtin_memcpy(&sum, d, sizeof sum);
        __builtin_memcpy(&x, a+i*sizeof x, sizeof x);
        __builtin_memcpy(&y, b+i*sizeof y, sizeof y);
        sum += (W)x * y;
        __builtin_memcpy(d, &sum, sizeof sum);
    }
}

KEEP void inplace(W *d, const W *a, W n)
{
    for (W i = 0; i < n; ++i) *d += a[i];
}

int main(void)
{
    W h = ~7ull, v[144];
    U x[136], y[136];
    int a[136], b[136];
    for (U i = 0; i < 136; ++i) {
        x[i] = ~0u - i * 0xdae31245u;
        y[i] = ~0u - i * 0x753a51b7u;
        a[i] = (int)(x[i] >> 1) - 0x472c5181;
        b[i] = (int)(y[i] >> 1) - 0x34b1ffee;
    }
    x[1] = y[1] = ~0u;
    a[0] = b[0] = a[1] = b[1] = -2147483647-1;
    for (U n = 0; n <= 133; ++n) {
        for (U i = 0; i < 144; ++i) v[i] = h + 0x9876543234567811ull * i;
        h = h * 37 + wide(x, y, n, h);
        h = h * 37 + narrow(x, y, n, h);
        h = h * 37 + previous(x+1, n, h);
        h = h * 37 + total(v+1, n, h);
        h = h * 37 + extend(y, n, h);
        h = h * 37 + signed_word(a, b, n, h);
        h = h * 37 + signed_sum(a+1, n, h);
        h = h * 37 + mixed(a, x, n, h);
        inplace(v+64, v+5, n);
        h = h * 37 + v[64];
        B *p = (B *)v;
        for (U pos = 0; pos < 313; ++pos) {
            accumulate(p+pos, p+7, p+173, n);
            for (U j = 0; j < sizeof(W); ++j) h = h * 31 + p[pos+j];
        }
    }
    printf("%llu\n", h);
    return 0;
}
