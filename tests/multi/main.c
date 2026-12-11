#include <stdio.h>
#include "common.h"

int main(void) {
  int a = a_compute(4);
  int b = b_compute(2);
  printf("a=%d b=%d counter=%d\n", a, b, shared_counter);
  return 0;
}
