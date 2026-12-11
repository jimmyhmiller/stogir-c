// Test 03: Structs, unions, bitfields, anonymous records, #pragma pack,
// designated initializers, compound literals, _Alignof, _Alignas, _Static_assert, _Generic.
#include <stddef.h>
#include <stdint.h>

struct Point {
  int x;
  int y;
};

struct Nested {
  struct Point p;
  int arr[4];
  union {
    struct {
      int a;
      int b;
    };
    long long raw;
  };
};

struct Bits {
  unsigned a : 3;
  int b : 5;
  unsigned : 0; // force next storage unit
  unsigned c : 4;
  signed d : 4;
};

#pragma pack(push, 1)
struct Packed {
  char c;
  int i;
  short s;
};
#pragma pack(pop)

struct Natural {
  char c;
  int i;
  short s;
};

_Static_assert(sizeof(struct Packed) == 7, "packed size must be 7");
_Static_assert(sizeof(struct Natural) == 12, "natural size must be 12");
_Static_assert(offsetof(struct Natural, i) == 4, "offsetof natural.i");
_Static_assert(offsetof(struct Packed, i) == 1, "offsetof packed.i");
_Static_assert(_Alignof(long long) == 8, "alignof long long");

// Global designated initializer with relocations & array size inference
int g_arr[] = { [0] = 10, [3] = 40, [1] = 20, [0] = 99 };
_Static_assert(sizeof(g_arr) == 4 * sizeof(int), "inferred array length 4");

int *g_ptr = &g_arr[3];
struct Point g_pts[] = { { .y = 2, .x = 1 }, { .x = 3, .y = 4 } };
struct Bits g_bits = { .a = 5, .b = -7, .c = 12, .d = -3 };

#define type_id(x) _Generic((x), \
  int: 1, \
  double: 2, \
  char *: 3, \
  default: 99)

int main(void) {
  if (g_arr[0] != 99 || g_arr[1] != 20 || g_arr[2] != 0 || g_arr[3] != 40) return 1;
  if (*g_ptr != 40) return 2;
  if (g_pts[0].x != 1 || g_pts[0].y != 2 || g_pts[1].x != 3 || g_pts[1].y != 4) return 3;
  if (g_bits.a != 5 || g_bits.b != -7 || g_bits.c != 12 || g_bits.d != -3) return 4;

  // Local designated initializer + anonymous struct/union access
  struct Nested n = {
    .arr = { [2] = 7, [0] = 3 },
    .p.y = 55,
    .p.x = 44,
    .a = 123,
    .b = 456,
  };
  if (n.p.x != 44 || n.p.y != 55) return 5;
  if (n.arr[0] != 3 || n.arr[1] != 0 || n.arr[2] != 7 || n.arr[3] != 0) return 6;
  if (n.a != 123 || n.b != 456) return 7;

  // Bitfield mutation (including compound assign & ++/--)
  struct Bits bf = { 0 };
  bf.a = 6;
  bf.b = -12;
  bf.c = 9;
  bf.d = -5;
  bf.a++;
  bf.b += 3;
  bf.d--;
  if (bf.a != 7 || bf.b != -9 || bf.c != 9 || bf.d != -6) return 8;

  // Compound literal
  struct Point p2 = (struct Point){ .y = 88, .x = 77 };
  if (p2.x != 77 || p2.y != 88) return 9;
  int cl_sum = ((int[]){ 1, 2, 3, 4 })[2] + ((int[]){ 10, 20 })[1];
  if (cl_sum != 23) return 10;

  // _Generic selection
  int gi = 0;
  double gd = 0.0;
  char *gs = "hi";
  short gsh = 0;
  if (type_id(gi) != 1 || type_id(gd) != 2 || type_id(gs) != 3 || type_id(gsh) != 99) return 11;

  // _Alignas
  _Alignas(32) int aligned_var = 5;
  if (((uintptr_t)&aligned_var & 31) != 0) return 12;
  if (aligned_var != 5) return 13;

  return 0;
}
