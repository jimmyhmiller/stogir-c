#include "common.h"

int shared_counter = 10;

// Same static function & static var name in both unit_a.c and unit_b.c!
static int hidden_val = 3;
static int hidden_helper(int x);
int hidden_helper(int x) { return x + hidden_val; }

int a_compute(int x) {
  shared_counter += 1;
  return hdr_double(hidden_helper(x));
}
