#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "zlib.h"
/* Compress and decompress generated text with zlib at levels 1, 6 and 9. */
int main(void) {
  const size_t n = 24u << 20;
  unsigned char *src = malloc(n);
  if (!src) return 3;
  static const char *words[] = {"the ", "quick ", "brown ", "fox ", "jumps ", "over ", "lazy ", "dog ", "and ", "runs ",
                                "away ", "from ", "a ", "big ", "cat ", "while ", "it ", "sleeps\n", "42 ", "3.14 "};
  unsigned x = 2463534242u;
  size_t i = 0;
  while (i < n) {
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    const char *w = words[x % 20];
    size_t l = strlen(w);
    if (i + l > n) l = n - i;
    memcpy(src + i, w, l);
    i += l;
    if ((x & 255) == 7 && i < n) src[i++] = (unsigned char)(x >> 8);
  }
  uLongf cap = compressBound(n);
  unsigned char *comp = malloc(cap), *back = malloc(n);
  if (!comp || !back) {
    free(back);
    free(comp);
    free(src);
    return 3;
  }
  int status = 0;
  int levels[] = {1, 6, 9};
  for (int k = 0; k < 3; k++) {
    uLongf clen = cap, blen = n;
    if (compress2(comp, &clen, src, n, levels[k]) != Z_OK) {
      status = 1;
      break;
    }
    if (uncompress(back, &blen, comp, clen) != Z_OK || blen != n || memcmp(back, src, n)) {
      status = 2;
      break;
    }
    printf("level %d: %lu bytes, adler %08lx\n", levels[k], (unsigned long)clen, adler32(1, comp, clen));
  }
  free(back);
  free(comp);
  free(src);
  return status;
}
