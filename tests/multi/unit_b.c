#include "common.h"

// Same static symbol names as unit_a.c — must NOT collide at link time!
static int hidden_val = 100;
static int hidden_helper(int x);
extern int hidden_helper(int x) { return x * hidden_val; }

int b_compute(int x) {
  shared_counter += 5;
  return hdr_double(hidden_helper(x));
}
