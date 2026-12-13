/* The same driver calls each implementation through an external symbol.
 * The odd trip count exercises scalar tails as well as full vectors. */
#include <stddef.h>
#include <stdint.h>

#ifndef DRIVER
uint32_t sum_words(const uint32_t *a, size_t n)
{
    uint32_t sum = 0;
    for (size_t i = 0; i < n; i++)
        sum += a[i];
    return sum;
}

uint32_t count_small(const uint32_t *a, size_t n)
{
    uint32_t count = 0;
    for (size_t i = 0; i < n; i++)
        count += a[i] < 0x40000000u;
    return count;
}

void mix_words(uint32_t *restrict dst, const uint32_t *restrict src, size_t n)
{
    for (size_t i = 0; i < n; i++)
        dst[i] = (dst[i] << 5) ^ (dst[i] >> 3) ^ src[i];
}

void mix_floats(float *restrict dst, const float *restrict src, size_t n)
{
    for (size_t i = 0; i < n; i++)
        dst[i] = 0.5f * dst[i] + src[i];
}

/* Change only the induction variable and bound types. The driver passes
 * exactly the same positive, representable length to both functions. */
void mix_floats_int(float *restrict dst, const float *restrict src, int n)
{
    for (int i = 0; i < n; i++)
        dst[i] = 0.5f * dst[i] + src[i];
}

/* A loop-carried dependency limits parallelism in the reduction. */
uint32_t hash_words(const uint32_t *a, size_t n)
{
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < n; i++)
        hash = (hash ^ a[i]) * 16777619u;
    return hash;
}
#else
#include <stdio.h>
#include <string.h>
#include <time.h>

extern uint32_t sum_words(const uint32_t *, size_t);
extern uint32_t count_small(const uint32_t *, size_t);
extern uint32_t hash_words(const uint32_t *, size_t);
extern void mix_words(uint32_t *, const uint32_t *, size_t);
extern void mix_floats(float *, const float *, size_t);
extern void mix_floats_int(float *, const float *, int);

enum { N = 4099, REPS = 30000 };
static uint32_t x[N], y[N];
static float a[N], b[N];

int main(int argc, char **argv)
{
    if (argc != 2) return 1;
    uint32_t result = 0, state = 1;
    for (size_t i = 0; i < N; i++) {
        state = state * 1664525u + 1013904223u;
        x[i] = state;
        y[i] = state >> 8;
        a[i] = (float)(state & 255);
        b[i] = (float)((state >> 8) & 255);
    }
    clock_t start = clock();
    if (!strcmp(argv[1], "sum_words")) {
        for (int r = 0; r < REPS; r++) result += sum_words(x, N);
    } else if (!strcmp(argv[1], "count_small")) {
        for (int r = 0; r < REPS; r++) result += count_small(x, N);
    } else if (!strcmp(argv[1], "mix_words")) {
        for (int r = 0; r < REPS; r++) mix_words(y, x, N);
    } else if (!strcmp(argv[1], "mix_floats")) {
        for (int r = 0; r < REPS; r++) mix_floats(a, b, N);
    } else if (!strcmp(argv[1], "mix_floats_int")) {
        for (int r = 0; r < REPS; r++) mix_floats_int(a, b, N);
    } else if (!strcmp(argv[1], "hash_words")) {
        for (int r = 0; r < REPS; r++) result += hash_words(x, N);
    } else return 1;
    clock_t elapsed = clock() - start;
    for (size_t i = 0; i < N; i++) {
        uint32_t word;
        memcpy(&word, &a[i], sizeof word);
        result = (result ^ word ^ y[i]) * 16777619u;
    }
    printf("%08x %.6f\n", result, 1000.0 * elapsed / CLOCKS_PER_SEC);
}
#endif
