#include <stdio.h>
#include <stdint.h>

// Use different values in every lane, including sign changes, carries and
// overflow. Hash the raw bytes so a single bad comparison mask is visible.
typedef unsigned char u8 __attribute__((vector_size(16)));
typedef unsigned short u16 __attribute__((vector_size(16)));
typedef unsigned int u32 __attribute__((vector_size(16)));
typedef unsigned long long u64 __attribute__((vector_size(16)));
typedef signed char i8 __attribute__((vector_size(16)));
typedef short i16 __attribute__((vector_size(16)));
typedef int i32 __attribute__((vector_size(16)));

#define BINOP(name, type, op) \
    static __attribute__((noinline)) u8 name(u8 a, u8 b) { \
        return (u8)((type)a op (type)b); \
    }
BINOP(add8, u8, +)
BINOP(add16, u16, +)
BINOP(add32, u32, +)
BINOP(add64, u64, +)
BINOP(sub8, u8, -)
BINOP(sub16, u16, -)
BINOP(sub32, u32, -)
BINOP(sub64, u64, -)
BINOP(mul16, u16, *)
BINOP(mul32, u32, *)
BINOP(eq8, u8, ==)
BINOP(eq16, u16, ==)
BINOP(eq32, u32, ==)
BINOP(gt8, i8, >)
BINOP(gt16, i16, >)
BINOP(lt32, i32, <)
BINOP(ult8, u8, <)
BINOP(ugt32, u32, >)
BINOP(bits_and, u64, &)
BINOP(bits_or, u32, |)
BINOP(bits_xor, u16, ^)

static uint32_t state = 0x783750a1;
static u8 value(void) {
    u8 a;
    for (int i = 0; i < 16; i++) {
        state = state * 1664525 + 1013904223;
        a[i] = state >> 24;
    }
    return a;
}

static __attribute__((noinline)) u32 tail(unsigned x) {
    u32 partial = {x, x + 3};
    return partial ^ (u32){x};
}

int main(void) {
    for (int k = 0; k < 5; ++k) {
        u32 t = tail(123 + k);
        if (t[0] || t[1] != 126 + k || t[2] || t[3]) return 1;
    }
    u8 (*const functions[])(u8, u8) = {
        add8, add16, add32, add64, sub8, sub16, sub32, sub64, mul16, mul32,
        eq8, eq16, eq32, gt8, gt16, lt32, ult8, ugt32, bits_and, bits_or, bits_xor
    };
    for (unsigned i = 0; i < sizeof functions / sizeof functions[0]; i++) {
        uint32_t h = 0;
        for (int k = 0; k < 137; k++) {
            u8 a = value(), b = value();
            if (k % 5 == 0)
                for (int j = 0; j < 6; j++) b[j] = a[j];
            u8 c = functions[i](a, b);
            for (int j = 0; j < 16; j++)
                h = 65599 * h + c[j];
        }
        printf("%u\n", h);
    }
}
