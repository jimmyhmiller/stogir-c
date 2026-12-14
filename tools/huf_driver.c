/* Link the same driver to each Linux zstd Huffman encoder. Emit tables,
   lengths and payloads for verification, or time groups of compressions. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

typedef size_t HUF_CElt;
typedef size_t Encoder(void *, size_t, const void *, size_t, const HUF_CElt *, int);
extern Encoder HUF_compress1X_usingCTable, HUF_compress4X_usingCTable;
extern size_t HUF_buildCTable_wksp(HUF_CElt *, const unsigned *, unsigned, unsigned,
                                   void *, size_t);

static unsigned char input[131072], output[262144];
static HUF_CElt table[257], workspace[16384];
static uint32_t state = 43;

static uint32_t random_word(void)
{
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
}

static uint64_t now(void)
{
    struct timespec t;
    if (clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &t)) exit(1);
    return (uint64_t)t.tv_sec * 1000000000 + t.tv_nsec;
}

static void check(Encoder *encode, size_t size, int flags)
{
    size_t n = encode(output, sizeof(output), input, size, table, flags);
    if (!n || n > sizeof(output)) exit(2);
    if (fwrite(&n, sizeof(n), 1, stdout) != 1 || fwrite(output, 1, n, stdout) != n)
        exit(3);
}

int main(int argc, char **argv)
{
    int passes = argc == 2 ? atoi(argv[1]) : 0;
    int bmi2 = __builtin_cpu_supports("bmi2") != 0;
    for (int bits = 8; bits <= 12; ++bits) {
        unsigned counts[256];
        for (int i = 0; i < 256; ++i) counts[i] = 1;
        for (size_t i = 0; i < sizeof(input); ++i) {
            uint32_t v = random_word();
            input[i] = (v & 15) < 6 ? (v >> 8) : ((v >> 8) & 7);
            ++counts[input[i]];
        }
        size_t depth = HUF_buildCTable_wksp(table, counts, 255, bits,
                                           workspace, sizeof(workspace));
        if (!depth || depth > (size_t)bits) return 1;
        if (!passes && fwrite(table, sizeof(table), 1, stdout) != 1) return 3;
        for (int streams = 1; streams <= 4; streams *= 4) {
            Encoder *encode = streams == 1 ? HUF_compress1X_usingCTable
                                           : HUF_compress4X_usingCTable;
            for (int flags = 0; flags <= bmi2; ++flags) {
                if (!passes) {
                    for (size_t n = 32; n <= sizeof(input); n += n < 320 ? 1 : 1793)
                        check(encode, n, flags);
                    /* Include every length used by the timed loop. */
                    for (int j = 0; j < 128; ++j)
                        check(encode, sizeof(input) - j, flags);
                    continue;
                }
                size_t bytes = 0;
                uint64_t start = now();
                for (int j = 0; j < passes; ++j)
                    bytes += encode(output, sizeof(output), input, sizeof(input) - (j & 127),
                                    table, flags);
                uint64_t elapsed = now() - start;
                printf("%d %zu %d %d %zu %llu\n", bits, depth, streams, flags, bytes,
                       (unsigned long long)elapsed);
            }
        }
    }
    return fflush(stdout) != 0;
}
