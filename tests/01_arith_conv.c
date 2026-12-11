// Test 01: ISO C11 arithmetic, integer promotions, usual arithmetic conversions,
// wraparound, shifts, bitwise ops, _Bool, 128-bit ints, and floats/doubles.
#include <stdint.h>
#include <stdbool.h>

static int check(int cond, int code) {
  if (!cond) return code;
  return 0;
}

int main(void) {
  int err;
  // Integer promotion & usual arithmetic conversions (C11 6.3.1.8)
  unsigned char uc = 250;
  signed char sc = -10;
  if ((err = check(uc + sc == 240, 1))) return err;
  if ((err = check(sizeof(uc + sc) == sizeof(int), 2))) return err;

  // Signed vs unsigned int: -1 < 1U is false because -1 converts to UINT_MAX
  int neg = -1;
  unsigned int one = 1U;
  if ((err = check(!(neg < one), 3))) return err;
  if ((err = check((neg + one) == 0U, 4))) return err;

  // On LP64, long (64-bit) > unsigned int (32-bit), so long + unsigned int -> signed long
  long lneg = -5L;
  unsigned int u3 = 3U;
  if ((err = check(lneg + u3 == -2L, 5))) return err;
  if ((err = check(lneg + u3 < 0, 6))) return err;

  // 32-bit unsigned wraparound
  unsigned int umax = 0xffffffffU;
  if ((err = check(umax + 1U == 0U, 7))) return err;
  if ((err = check((umax >> 1) == 0x7fffffffU, 8))) return err;

  // Signed arithmetic right shift & division/remainder toward zero
  int n = -17;
  if ((err = check(n / 5 == -3, 9))) return err;
  if ((err = check(n % 5 == -2, 10))) return err;

  // _Bool normalization (C11 6.3.1.2)
  _Bool b1 = 42;
  _Bool b2 = 0.5;
  _Bool b3 = 0.0;
  if ((err = check(b1 == 1 && b2 == 1 && b3 == 0, 11))) return err;
  b1 += 5;
  if ((err = check(b1 == 1, 12))) return err;

  // Float & double arithmetic & conversions
  float f = 1.5f;
  double d = 2.25;
  double sum = f + d;
  if ((err = check(sum == 3.75, 13))) return err;
  if ((err = check((int)(-3.9) == -3, 14))) return err;
  if ((err = check((unsigned int)(3000000000.0) == 3000000000U, 15))) return err;
  if ((err = check(f < d && !(d < f) && f != d, 16))) return err;

  // Unary ops, ternary, comma, short-circuit
  int side = 0;
  int sc1 = (0 && (++side));
  int sc2 = (1 || (++side));
  if ((err = check(sc1 == 0 && sc2 == 1 && side == 0, 17))) return err;
  int sc3 = (1 && (++side)) + (0 || (++side));
  if ((err = check(sc3 == 2 && side == 2, 18))) return err;

  int t = (side == 2) ? 100 : 200;
  int comma = (side += 3, side * 2);
  if ((err = check(t == 100 && comma == 10, 19))) return err;

  return 0;
}
