// Bit-fields without a name, of no bits, packed and aligned: what they do to the record.
#include <stddef.h>

#if defined(__aarch64__) && !defined(__APPLE__)
#define ARM(yes, no) yes // AAPCS64: an unnamed bit-field aligns its record like any other.
#else
#define ARM(yes, no) no
#endif
#define IS(type, size, align) \
  _Static_assert(sizeof(type) == (size) && _Alignof(type) == (align), #type)

struct Barrier { char a; int : 0; char b; };
struct Gap { char a; int : 5; char b; };
union NoBits { int : 0; char b; };
union Wide { int : 17; char b; };
struct __attribute__((packed)) Tight { char a; int : 0; char b; };
IS(struct Barrier, ARM(8, 5), ARM(4, 1));
IS(struct Gap, ARM(4, 3), ARM(4, 1));
IS(union NoBits, ARM(4, 1), ARM(4, 1));
IS(union Wide, ARM(4, 3), ARM(4, 1));
IS(struct Tight, ARM(8, 5), ARM(4, 1));

struct Placed { _Bool a : 1; unsigned char b : 1 __attribute__((aligned(8))); char c; };
IS(struct Placed, 16, 8);
_Static_assert(offsetof(struct Placed, c) == 9, "b");

#pragma pack(push, 4)
struct __attribute__((packed)) Both { long long a : 7; char b; };
#pragma pack(pop)
IS(struct Both, 4, 4);

// Fields of one word are written through the whole of it, and nothing beside it is.
struct Neighbors {
  unsigned char before;
  unsigned a : 5, b : 7, c : 12;
  unsigned char middle;
  unsigned d : 3;
  unsigned : 0;
  unsigned e : 9;
  unsigned char after[2];
};

__attribute__((noinline)) unsigned set(struct Neighbors *p, unsigned v) {
  p->a = v;
  p->b = v >> 3;
  p->c += v;
  p->d = p->b;
  p->e = p->c - p->d;
  return p->a + p->e;
}

int main(void) {
  struct Neighbors n = { 0xa5, 1, 2, 3, 0x5a, 4, 5, { 0x77, 0x88 } };
  if (set(&n, 0x1ff) != 0x1f + ((0x202 - 7) & 0x1ff)) return 1;
  if (n.before != 0xa5 || n.middle != 0x5a || n.after[0] != 0x77 || n.after[1] != 0x88) return 2;
  if (n.a != 0x1f || n.b != 0x3f || n.c != 0x202 || n.d != 7 || n.e != 0x1fb) return 3;
  return 0;
}
