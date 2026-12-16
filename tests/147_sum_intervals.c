// Start in the middle of a stream. The group count is relative to
// first, and the destination may overlap before, inside or after it.
extern int printf(const char *, ...);
typedef unsigned U;
typedef unsigned long N;
typedef unsigned long long W;
#define KEEP static __attribute__((noinline))

KEEP void interval(U *out, const U *a, const U *b, int first, int end)
{
    for (int i = first; i < end; ++i)
        *out += a[i] * b[i];
}

KEEP void unsigned_interval(U *out, const U *a, N first, N end)
{
    for (N i = first; i < end; ++i)
        *out += a[i];
}

KEEP void post_interval(U *out, const U *a, long first, long end)
{
    long i = first;
    do {
        *out += a[i];
        ++i;
    } while (i < end);
}

KEEP W wide_interval(const U *a, const U *b, N first, N end, W seed)
{
    for (N i = first; i < end; ++i)
        seed += (W)a[i] * b[i];
    return seed;
}

KEEP U local_interval(const U *a, const U *b, long first, long end, U seed)
{
    for (long i = first; i < end; ++i)
        seed += a[i] * b[i];
    return seed;
}

KEEP U preceding(const U *a, const U *b, U first, U end, U seed)
{
    U previous = seed;
    for (U i = first; i < end; ++i) {
        previous = seed;
        seed += a[i] * b[i];
    }
    return previous ^ (seed * 37);
}

int main(void)
{
    U v[384];
    U *a = v + 16, *b = v + 104;
    W h = 53;
    for (int first = -7; first <= 19; ++first) {
        for (int count = -2; count <= 145; ++count) {
            int end = first + count;
            int pos[] = {first-1, first, first+1, first+7, first+8, first+count/2,
                         end-1, end, end+1, 88+first, 88+end-1, 308};
            for (U i = 0; i < 384; ++i) v[i] = (i+(U)h)*0x9e3779b9u;
            for (U j = 0; j < sizeof pos / sizeof *pos; ++j) {
                U *out = a + pos[j];
                interval(out, a, b, first, end);
                h = h * 31 + *out;
                unsigned_interval(out, v, first+16, end+16);
                h = h * 31 + *out;
                post_interval(out, a, first, end);
                h = h * 31 + *out;
            }
            h += local_interval(a, b, first, end, (U)h);
            h += preceding(v, v+88, first+16, end+16, (U)h);
            h = wide_interval(v, v+88, first+16, end+16, h);
            for (U i = 0; i < 384; ++i) h = h * 37 + v[i];
        }
    }
    // A reversed unsigned interval can give a large wrapping count.
    unsigned_interval(0, 0, ~(N)0-3, 5);
    h = wide_interval(0, 0, ~(N)0-3, 77, h);
    printf("%llu\n", h);
    return 0;
}
