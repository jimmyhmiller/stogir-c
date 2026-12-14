#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

__attribute__((noinline))
size_t scale(float *dst, const float *src, size_t first, size_t end)
{
    size_t i;
    for (i = first; i < end; ++i)
        dst[i] = 0.5f * dst[i] + src[i];
    return i;
}

__attribute__((noinline))
unsigned long long add(double *dst, const double *src,
                       unsigned long long first, unsigned long long end)
{
    unsigned long long i;
    for (i = first; i < end; i += 1)
        dst[i] += src[i];
    return i;
}

/* A narrower induction variable can wrap before it reaches a wide bound. */
__attribute__((noinline))
unsigned narrow(float *dst, unsigned i, size_t end)
{
    for (; i < end; ++i)
        dst[i] += 1.0f;
    return i;
}

__attribute__((noinline))
unsigned sum(const unsigned *src, size_t first, size_t end, unsigned initial)
{
    for (size_t i = first; i < end; ++i)
        initial += src[i];
    return initial;
}

__attribute__((noinline))
unsigned below(const unsigned *src, int first, int end, unsigned initial)
{
    for (int i = first; i < end; ++i)
        initial += src[i] < 0x80000001u;
    return initial;
}

__attribute__((noinline))
unsigned count(const unsigned *src, size_t end)
{
    unsigned n = 0;
    for (size_t i = 0; i < end; ++i)
        n += src[i] < 2u;
    return n;
}

/* A folded self-copy has no work, even for overlapping arrays.
 * The initializer runs once and the final counter remains visible. */
__attribute__((noinline))
size_t unchanged(unsigned *x, const unsigned *y, size_t first, size_t end)
{
    size_t i;
    for (i = first; i < end; ++i)
        x[i] = (x[i] - y[i]) + y[i];
    return i;
}

__attribute__((noinline))
unsigned repeated(const unsigned *x, unsigned seed, int first, int *after)
{
    int i;
    unsigned sum = 11;
    for (i = first; i <= 7; ++i)
        sum += (x[i] ^ x[i]) | seed;
    *after = i;
    return sum;
}

__attribute__((noinline))
unsigned multiples(const unsigned *x, size_t end)
{
    unsigned product = 3;
    for (size_t i = 0; i < end; ++i)
        product *= x[i] << 2;
    return product;
}

static int check_shortcuts(void)
{
    unsigned data[80], ref[80];
    for (unsigned i = 0; i < 80; ++i)
        ref[i] = data[i] = 1u | (i * 0x179a4bu);
    if (unchanged(NULL, NULL, SIZE_MAX, 3) != SIZE_MAX ||
        unchanged(NULL, NULL, 0, 0) != 0 || multiples(NULL, 0) != 3)
        return 1;
    for (int start = -32; start <= 12; ++start) {
        int after;
        unsigned seed = 0x80000103u + start;
        unsigned expected = 11 + (start < 8 ? 8 - start : 0) * seed;
        if (repeated(data + 32, seed, start, &after) != expected ||
            after != (start < 8 ? 8 : start))
            return 2;
    }
    unsigned product = 3;
    for (size_t end = 0; end < 72; ++end) {
        if (unchanged(data + 1, data, 3, end) != (end < 3 ? 3 : end))
            return 3;
        /* Sixteen multiples of four always give zero. Fifteen need
         * the actual values of the factors. */
        if (multiples(data, end) != product)
            return 4;
        product *= ref[end] * 4u;
    }
    for (unsigned i = 0; i < 80; ++i)
        if (data[i] != ref[i]) return 5;
    return 0;
}

__attribute__((noinline))
void mix(unsigned *dst, const unsigned *x, const unsigned *y, size_t n)
{
    for (size_t i = 0; i < n; ++i)
        dst[i] = (x[i] + 11u) ^ (y[i] << 1);
}

/* Either input can read an earlier store. Check the distances around
 * each vector and group boundary, including two overlapping inputs. */
static int check_overlap(void)
{
    static const int offsets[] = {
        -33, -17, -16, -15, -8, -7, -4, -3, -1, 0,
        1, 3, 4, 7, 8, 15, 16, 17, 33
    };
    unsigned data[160];
    volatile unsigned ref[160];
    for (size_t a = 0; a < sizeof offsets / sizeof *offsets; ++a) {
        for (size_t b = 0; b < sizeof offsets / sizeof *offsets; ++b) {
            for (size_t n = 0; n <= 67; ++n) {
                size_t dst = 40 + n % 4;
                size_t x = dst + offsets[a], y = dst + offsets[b];
                for (unsigned i = 0; i < 160; ++i)
                    data[i] = ref[i] = i * 0x928121bdu;
                for (size_t i = 0; i < n; ++i)
                    ref[dst + i] = (ref[x + i] + 11u) ^ (ref[y + i] << 1);
                mix(data + dst, data + x, data + y, n);
                for (unsigned i = 0; i < 160; ++i)
                    if (data[i] != ref[i]) return 1;
            }
        }
    }
    return 0;
}

static int check_words(void)
{
    unsigned data[160];
    const unsigned edge[] = { 0, 1, 2, 0x7fffffffu, 0x80000000u, 0x80000001u, ~0u };
    for (unsigned i = 0; i < 160; ++i)
        data[i] = i % 2 ? edge[i % 7] : i * 0x928121bdu;
    if (sum(NULL, SIZE_MAX - 4, 40, 7) != 7) return 1;
    for (int start = 0; start < 11; ++start) {
        for (int n = 0; n < 145; ++n) {
            volatile const unsigned *p = data + start;
            unsigned a = ~3u, b = ~3u, c = 0;
            for (int i = 0; i < n; ++i) {
                a += p[i];
                b += p[i] < 0x80000001u;
                c += p[i] < 2u;
            }
            if (sum(data, start, start + n, ~3u) != a ||
                below(data + 11, start - 11, start + n - 11, ~3u) != b ||
                count(data + start, n) != c)
                return 1;
        }
    }
    return 0;
}

int main(void)
{
    float a[160];
    double b[160];
    volatile float ref_a[160];
    volatile double ref_b[160];
    if (scale(NULL, NULL, SIZE_MAX - 4, 78) != SIZE_MAX - 4 ||
        scale(NULL, NULL, 0, 0) != 0 ||
        add(NULL, NULL, UINT64_MAX, 32) != UINT64_MAX ||
        narrow(NULL, UINT32_MAX, 71) != UINT32_MAX)
        return 1;

    /* Cover exact aliases, both directions of partial overlap, unaligned
     * starts, and all tails up to four vector groups. */
    for (int delta = -24; delta <= 24; ++delta) {
        for (size_t end = 0; end <= 67; ++end) {
            size_t first = end % 5;
            for (int i = 0; i < 160; ++i) {
                a[i] = ref_a[i] = (float)(i % 13);
                b[i] = ref_b[i] = i % 17;
            }
            size_t i;
            for (i = first; i < end; ++i) {
                ref_a[32 + delta + i] = 0.5f * ref_a[32 + delta + i] + ref_a[32 + i];
                ref_b[32 + delta + i] += ref_b[32 + i];
            }
            if (scale(a + 32 + delta, a + 32, first, end) != i ||
                add(b + 32 + delta, b + 32, first, end) != i)
                return 2;
            for (unsigned j = 0; j < 160; ++j)
                if (a[j] != ref_a[j] || b[j] != ref_b[j])
                    return 3;
        }
    }
    if (check_words()) return 4;
    if (check_overlap()) return 5;
    if (check_shortcuts()) return 6;
    puts("unsigned streams passed");
    return 0;
}
