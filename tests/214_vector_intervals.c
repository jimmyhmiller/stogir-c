/* Both edges of vector trip guards. The surrounding fields must survive. */
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    unsigned price, off, ml, literals, rest[3];
} Item;
enum { MAX = 320 };
static Item a[MAX], ref[MAX];

static unsigned tested;
static void prepare(int pos, int n, int step, int before) {
    memset(a, 0xba, sizeof a);
    memcpy(ref, a, sizeof a);
    for (int i = 0; i < n; i += step) {
        int idx = pos + i + before;
        ref[idx].price = 1u << 30;
        ref[idx].literals = 1;
    }
}

// The null base makes any spurious iteration of an empty range fault.
// Exercise both guard edges, including empty ranges that would span
// nearly the whole domain if compared after modular subtraction.
#define TEST_RANGES(T, ID, LOW, HIGH)                                                              \
    __attribute__((noinline)) static void ID##_inc(Item *q, T i, T end) {                          \
        while (i < end) {                                                                          \
            ++i;                                                                                   \
            q[i].price = 1u << 30;                                                                 \
            q[i].literals = 1;                                                                     \
        }                                                                                          \
    }                                                                                              \
    __attribute__((noinline)) static void ID##_dec(Item *q, T end, T j) {                          \
        while (j > end) {                                                                          \
            --j;                                                                                   \
            q[j].price = 1u << 30;                                                                 \
            q[j].literals = 1;                                                                     \
        }                                                                                          \
    }                                                                                              \
    __attribute__((noinline)) static void ID##_evens(Item *q, T start, T end) {                    \
        for (T i = start; i < end; i += 2) {                                                       \
            q[i].price = 1u << 30;                                                                 \
            q[i].literals = 1;                                                                     \
        }                                                                                          \
    }                                                                                              \
    static int check_##ID(void) {                                                                  \
        for (int start = 1; start < 13; ++start)                                                   \
            for (int n = -1; n <= 269; ++n) {                                                      \
                T i = start, j = start + n;                                                        \
                prepare(start, n, 1, 1);                                                           \
                ID##_inc(a, i, j);                                                                 \
                if (memcmp(a, ref, sizeof a))                                                      \
                    return __LINE__;                                                               \
                prepare(start, n, 1, 0);                                                           \
                ID##_dec(a, i, j);                                                                 \
                if (memcmp(a, ref, sizeof a))                                                      \
                    return __LINE__;                                                               \
                prepare(start, n, 2, 0);                                                           \
                ID##_evens(a, i, j);                                                               \
                if (memcmp(a, ref, sizeof a))                                                      \
                    return __LINE__;                                                               \
                tested += 3;                                                                       \
            }                                                                                      \
        for (int i = 0; i <= 30; i++)                                                              \
            for (int j = 0; j <= 30; j++) {                                                        \
                T start = (HIGH) - i, end = (LOW) + j;                                             \
                ID##_inc(0, start, end);                                                           \
                ID##_dec(0, start, end);                                                           \
                ID##_evens(0, start, end);                                                         \
                ID##_inc(0, end, end);                                                             \
                ID##_dec(0, start, start);                                                         \
                ID##_evens(0, start, start);                                                       \
                tested += 6;                                                                       \
            }                                                                                      \
        return 0;                                                                                  \
    }
TEST_RANGES(uint32_t, u32, 0u, UINT32_MAX)
TEST_RANGES(int32_t, s32, INT32_MIN, INT32_MAX)
TEST_RANGES(uint64_t, u64, UINT64_C(0), UINT64_MAX)
TEST_RANGES(int64_t, s64, INT64_MIN, INT64_MAX)
int main(void) {
    if (check_u32() || check_s32() || check_u64() || check_s64())
        return 1;
    for (int low = -64; low <= 0; ++low)
        for (int high = low; high <= 64; ++high) {
            prepare(96 + low, high - low, 1, 1);
            s32_inc(a + 96, low, high);
            if (memcmp(a, ref, sizeof a))
                return 2;
            prepare(96 + low, high - low, 1, 0);
            s32_dec(a + 96, low, high);
            if (memcmp(a, ref, sizeof a))
                return 3;
            prepare(96 + low, high - low, 2, 0);
            s32_evens(a + 96, low, high);
            if (memcmp(a, ref, sizeof a))
                return 4;
            tested += 3;
        }
    printf("Verified %u ranges\n", tested);
    return 0;
}
