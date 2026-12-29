// Independent reads on the two arms and a write one element ahead.
// The next iteration may read either the original or the new value.
typedef unsigned W;
#ifdef NARROW_INDEX
typedef unsigned Index;
#else
typedef unsigned long Index;
#endif
enum { cap = 522 };

#define ADVANCE(x, n) \
    for (Index i = 0; i < (n); ++i) { \
        if (x[0][i] >= 8) continue; \
        if (x[1][i] < 8) x[0][i] += x[2][i] * x[3][i]; \
        x[1][i+1] = x[2][i] + x[3][i] * x[4][i]; \
    }

#define OTHER(x, n) \
    for (Index i = 0; i < (n); ++i) { \
        if (x[2][i] >= 8) x[0][i] = x[2][i] + x[3][i] * x[4][i]; \
        else x[1][i] = x[0][i] + x[3][i] * x[3][i]; \
    }

#define JOIN(x, n) \
    for (Index i = 0; i < (n); ++i) { \
        if (x[0][i] <= 8) { \
            x[1][i] += x[3][i] * x[3][i]; \
            if (x[1][i] > x[0][i]) x[2][i] += x[3][i] * x[4][i]; \
        } else x[2][i] += x[4][i] * x[4][i]; \
        x[0][i] = x[1][i] + x[2][i] * x[3][i]; \
    }

#ifndef DRIVER
#define CASES(T) \
    T data_##T[5][cap]; \
    void advance_##T(unsigned n) { ADVANCE(data_##T, n) } \
    void other_##T(unsigned n) { OTHER(data_##T, n) } \
    void join_##T(unsigned n) { JOIN(data_##T, n) }
#else
#include <stdio.h>
#include <string.h>
#define CASES(T) \
    extern T data_##T[5][cap]; \
    void advance_##T(unsigned); \
    void other_##T(unsigned); \
    void join_##T(unsigned); \
    static int test_##T(unsigned n, unsigned mask) { \
        T model[5][cap]; \
        for (unsigned i = 0; i <= n; ++i) { \
            unsigned bit = mask >> (i % 16) & 1; \
            model[0][i] = 8 * bit + (i % 7); \
            model[1][i] = (i * 7 + 5) % 16; \
            model[2][i] = 8 * bit + i % 3; \
            model[3][i] = (i + 1) % 5; \
            model[4][i] = (i * 3 + 7) % 6; \
        } \
        for (unsigned j = 0; j < 5; ++j) \
            memcpy(data_##T[j], model[j], (n+1)*sizeof(T)); \
        for (unsigned test = 0; test < 3; ++test) { \
            if (test == 0) { advance_##T(n); ADVANCE(model, n) } \
            if (test == 1) { other_##T(n); OTHER(model, n) } \
            if (test == 2) { join_##T(n); JOIN(model, n) } \
            for (unsigned j = 0; j < 5; ++j) { \
                if (memcmp(data_##T[j], model[j], (n+1)*sizeof(T))) { \
                    fprintf(stderr, "%s test %u field %u n %u mask %x\n", #T, test, j, n, mask); \
                    return 1; \
                } \
            } \
        } \
        return 0; \
    }
#endif

CASES(W)
CASES(float)
CASES(double)

#ifdef DRIVER
static int check(unsigned n, unsigned mask) {
    return test_W(n, mask) || test_float(n, mask) || test_double(n, mask);
}
int main(void) {
    for (unsigned n = 0; n < cap; ++n) {
        if (check(n, 0) || check(n, 65535) || check(n, 0x5555) || check(n, 0x8001)) return 1;
    }
    for (unsigned mask = 0; mask < 65536; ++mask)
        if (check(67, mask)) return 1;
    return 0;
}
#endif
