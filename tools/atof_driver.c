/* Single-threaded speedtest1 capture and replay. The binary files use host
 * byte order. Each input has a packed length and encoding, then length bytes.
 * Each output is an int32 return value followed by the exact double bits. */
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

_Static_assert(sizeof(int) == 4 && sizeof(double) == 8, "unexpected ABI");

static void answer(FILE *out, int ret, const double *value) {
  if (fwrite(&ret, 4, 1, out) != 1 || fwrite(value, 8, 1, out) != 1)
    abort();
}

#ifdef CAPTURE
static FILE *inputs, *answers;

static void finish(void) {
  if (fclose(inputs) || fclose(answers))
    abort();
}

void record_input(const char *z, int length, unsigned char enc) {
  if (!inputs) {
    inputs = fopen(INPUTS, "wb");
    answers = fopen(ANSWERS, "wb");
    if (!inputs || !answers || atexit(finish))
      abort();
  }
  if (length < 0 || length > 0xffffff)
    abort();
  uint32_t header = ((uint32_t)length << 8) | enc;
  if (fwrite(&header, 4, 1, inputs) != 1 ||
      (length && fwrite(z, 1, length, inputs) != (size_t)length))
    abort();
}

void record_answer(int ret, const double *value) {
  answer(answers, ret, value);
}
#else
extern int sqlite3AtoF(const char *, double *, int, unsigned char);

int main(int argc, char **argv) {
  if (argc != 3)
    return 1;
  int dump = !strcmp(argv[2], "dump");
  int passes = dump ? 1 : atoi(argv[2]);
  FILE *file = fopen(argv[1], "rb");
  if (!file || passes < 1 || fseek(file, 0, SEEK_END))
    return 2;
  long size = ftell(file);
  if (size <= 0 || fseek(file, 0, SEEK_SET))
    return 2;
  char *data = malloc(size);
  if (!data || fread(data, 1, size, file) != (size_t)size || fclose(file))
    return 2;

  uint64_t sum = 0, calls = 0;
  for (int i = 0; i < passes; ++i) {
    const char *end = data + size;
    for (const char *p = data; p < end;) {
      uint32_t header;
      if (end - p < 4)
        return 3;
      memcpy(&header, p, 4);
      p += 4;
      int length = header >> 8;
      if (end - p < length)
        return 3;
      double value;
      int ret = sqlite3AtoF(p, &value, length, header & 255);
      p += length;
      if (dump)
        answer(stdout, ret, &value);
      uint64_t bits;
      memcpy(&bits, &value, 8);
      sum += bits + (uint64_t)ret;
      ++calls;
    }
  }
  free(data);
  if (!dump)
    printf("Verification Hash: %" PRIu64 " %016" PRIx64 "\n", calls, sum);
  return fflush(stdout) != 0;
}
#endif
