#include <stdio.h>
#include <stdint.h>

/* Repeated dispatch, including a duplicate destination and live state on
   every edge. Neither a jump table nor a large set of per-case calculations
   should change the result. */
static unsigned run(const unsigned char *code, unsigned x)
{
    static void *targets[] = {&&add, &&mul, &&end, &&sub, &&flip, &&add, &&step};
    goto *targets[*code++];
add:
    x += 7;
    goto *targets[*code++];
mul:
    x *= 13;
    goto *targets[*code++];
sub:
    x -= 21;
    goto *targets[*code++];
flip:
    x = ~x;
    goto *targets[*code++];
step:
    x ^= x >> 2;
    goto *targets[*code++];
end:
    return x;
}

static __attribute__((noinline)) int choose(uint64_t x, int a)
{
    /* Exercise displacements across variable-length assembly fragments. */
    switch (x) {
    case 31: return a - 7;
    case 32: return a * 13;
    case 34:
#if defined(__x86_64__)
        __asm__ volatile("nop; nop; nop" ::: "memory");
#endif
        return a ^ 2;
    case 35: return a + 33;
    case 36: return a - 29;
    case 38: return a * 3;
    case 39: return a / 2;
    default: return -1;
    }
}

/* An escaped or mutated table must still be read from memory. */
static __attribute__((noinline)) void patch(const void **address, const void *target)
{
    *address = target;
}

static int mutable_jump(unsigned i)
{
    static const void *entries[] = {&&a, &&b, &&c, &&d, &&e, &&a};
    patch(&entries[0], &&e);
    entries[2] = &&b;
    goto *entries[i];
a:  return 11;
b:  return 22;
c:  return 33;
d:  return 44;
e:  return 55;
}

/* One dispatch uses an ordinary label pointer. Both paths need the same
   representation even though their values were computed differently. */
static int mixed_jump(unsigned i)
{
    static void *entries[] = {&&a, &&b, &&c, &&d, &&e, &&a};
    if (i < 6)
        goto *entries[i];
    void *p = i == 6 ? &&c : &&d;
    goto *p;
a:  return 5;
b:  return 7;
c:  return 11;
d:  return 13;
e:  return 17;
}

static unsigned unpack(uint32_t value)
{
    union { uint32_t word; uint8_t bytes[4]; uint16_t halves[2]; } v;
    v.word = value;
    return v.bytes[0] * 3 + v.bytes[1] * 5 + v.halves[1] + v.bytes[3];
}

int main(void)
{
    static const unsigned char code[] = {0, 1, 6, 3, 4, 5, 6, 1, 2};
    uint32_t x = 0;
    for (int i = -3; i < 50; ++i) {
        x = run(code, x) + choose(i, i + 5);
        x += unpack(x) + choose(UINT64_C(0x100000000) + i, 23);
    }
    for (unsigned i = 0; i < 6; ++i)
        x = 19*x + mutable_jump(i);
    for (unsigned i = 0; i < 8; ++i)
        x = 23*x + mixed_jump(i);
    printf("%u\n", x);
    return 0;
}
