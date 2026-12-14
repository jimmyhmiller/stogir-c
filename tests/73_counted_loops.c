#include <stdint.h>
#include <stdio.h>

#define KEEP __attribute__((noinline))

/* The final value of i, the previous state, and every temporary matter. */
KEEP uint64_t digest(const uint32_t *words, uint64_t start, uint64_t end,
                     uint32_t seed, uint64_t *after) {
    uint32_t a = seed, prev = ~seed;
    uint64_t i;
    for (i = start; i < end; ++i) {
        uint32_t next = (a << 20) + words[i - start];
        prev = a;
        a = next;
    }
    *after = i;
    return ((uint64_t)prev << 32) | a;
}

KEEP uint64_t total(uint64_t first, uint64_t end, uint64_t seed) {
    for (uint64_t i = first; i < end; i += 1)
        seed = seed * 257 + i;
    return seed;
}

/* Both bounds and counters can change in a loop body. */
KEEP unsigned changing(uint64_t n, uint64_t first) {
    unsigned count = 0;
    for (uint64_t i = first; i < n; ++i) {
        ++count;
        n -= 1;
    }
    return count;
}

KEEP unsigned skipping(uint64_t n) {
    unsigned count = 0;
    for (uint64_t i = 0; i < n; ++i) {
        ++count;
        i += 2;
    }
    return count;
}

/* Without a step, every continue must run the condition exactly once. */
KEEP unsigned no_step(unsigned n) {
    unsigned sum = 0, i;
    for (i = 0; i++ < n;) {
        switch (i % 4) {
        case 0: continue;
        case 1: sum += i; continue;
        case 2: sum += 7; break;
        default: break;
        }
        sum += 3;
    }
    return 100 * i + sum;
}

int main(void) {
    if (no_step(0) != 100 || no_step(8) != 932) return 4;
    static const uint64_t starts[] = {
        0, 7, UINT64_C(0x7ffffffffffffff8), UINT64_MAX - 19
    };
    uint32_t words[19];
    for (unsigned i = 0; i < 19; ++i)
        words[i] = (i + 7) * UINT32_C(2654435761);
    for (unsigned s = 0; s < sizeof starts / sizeof starts[0]; ++s) {
        uint64_t start = starts[s], want = words[s], after;
        uint32_t a = words[s], prev = ~a;
        for (unsigned n = 0; n <= 19; ++n) {
            uint64_t end = start + n;
            if (digest(words, start, end, words[s], &after) != (((uint64_t)prev << 32) | a)
                    || after != end || total(start, end, words[s]) != want)
                return 1;
            if (changing(end, start) != (n + 1) / 2 || skipping(n) != (n + 2) / 3)
                return 2;
            if (n < 19) {
                prev = a;
                a = (a << 20) + words[n];
                want = want * 257 + end;
            }
        }
        if (start && (digest(words, start, start - 1, 0, &after) != UINT64_C(0xffffffff00000000)
                || after != start || total(start, start - 1, 42) != 42))
            return 3;
    }
    puts("counted loops passed");
    return 0;
}
