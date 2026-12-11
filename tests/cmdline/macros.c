// Built with the -D and -U flags test.py's test_cmdline_macros gives: an
// object-like and a function-like macro, a definition that -U takes away and a
// later -D puts back, and -D NAME alone, which defines NAME as 1.
#include <stdio.h>

int NAMED(twice)(int x) { return 2 * x; }

int main(void) {
#ifdef GONE
  puts("GONE is defined");
#endif
  printf("%d %d %d %s\n", NAMED(twice)(VALUE), AGAIN, PLAIN, WORD);
  return 0;
}
