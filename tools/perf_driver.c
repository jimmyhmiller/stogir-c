/* A common driver for fuzz_perf.py. Each kernel is a separate translation
 * unit so the caller cannot hoist, inline, or discard a timed invocation. */
#define _POSIX_C_SOURCE 200809L
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

extern uint32_t kernel(uint32_t *restrict, const uint32_t *restrict, size_t, uint32_t);

enum { N = 4099 };
static uint32_t x[N], y[N];

static uint64_t checksum(uint64_t value) {
    for (size_t i = 0; i < N; ++i) {
        value = (value ^ x[i]) * UINT64_C(1099511628211);
        value = (value ^ y[i]) * UINT64_C(1099511628211);
    }
    return value;
}

static uint64_t nanos(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &ts)) exit(2);
    return (uint64_t)ts.tv_sec * 1000000000 + ts.tv_nsec;
}

int main(int argc, char **argv) {
    if (argc != 2) return 1;
    unsigned long reps = strtoul(argv[1], 0, 10);
    uint32_t state = 1;
    for (size_t i = 0; i < N; ++i) {
        state = state * 1664525u + 1013904223u;
        x[i] = state;
        state = state * 1664525u + 1013904223u;
        y[i] = state;
    }
    /* Exercise short inputs, cleanup iterations and untouched memory. */
    uint64_t hash = 1;
    for (size_t n = 0; n <= 33; ++n) {
        state = kernel(x, y, n, state);
        hash = checksum(hash ^ state);
    }
    uint64_t start = nanos();
    for (unsigned long r = 0; r < reps; ++r) {
        state = kernel(x, y, N, state) + 0x9e3779b9u;
        /* Maintain input variation even for shifts and masks. */
        x[r % N] ^= state;
    }
    uint64_t elapsed = nanos() - start;
    printf("%016" PRIx64 " %" PRIu64 "\n", checksum(hash ^ state), elapsed);
}
