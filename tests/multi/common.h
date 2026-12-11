#pragma once

extern int shared_counter;
int a_compute(int x);
int b_compute(int x);

static inline int hdr_double(int x) {
  return x * 2;
}
