#include <stdint.h>
#include <stdio.h>

static uint32_t rounds;
static uint16_t serial;
static volatile unsigned samples;
static struct { int first, second; } pair;

static __attribute__((noinline)) int loop(unsigned n, int *alias)
{
    while (n--) {
        ++rounds;
        --serial;
        pair.first = (n & 1) ? (int)rounds : serial;
        pair.second = (int)rounds;
        ++samples;
        *alias += (int)(n & 7);
    }
    return pair.second;
}

typedef union { uint64_t bits; unsigned char raw[8]; } word;
static __attribute__((aligned(256))) void aligned_function(void);
static void aligned_function(void) { }

int main(void)
{
    int other = 0;
    int x = loop(31, &other);
    int y = loop(64, &pair.second);
    word w = (word)(uint64_t)0x1122334455667788ULL;
    int v __attribute__((aligned(64)));
    printf("%d %d %u %d %u %d %d %u\n", x, y, rounds, serial, samples,
           pair.first, other, w.raw[6]);
    printf("%zu %zu\n", __alignof__(v), __alignof__(aligned_function));
    return 0;
}
