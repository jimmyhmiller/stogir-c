// Scalar Arm conversion rounds halfway to even regardless of FPCR.
#include <stdio.h>
#if defined(__aarch64__)
#include <arm_neon.h>
#include <fenv.h>
#include <limits.h>
#include <math.h>

#if !__has_builtin(__builtin_neon_vcvtns_s32_f32)
#error Missing Arm scalar conversion
#endif

static __attribute__((noinline)) long nearest(float x)
{
    return vcvtns_s32_f32(x);
}

static int check(void)
{
    static const float input[] = {
        0.0f, -0.0f, 0.5f, -0.5f, 1.5f, -1.5f, 2.5f, -2.5f,
        2.75f, -2.75f, 0x1.fffffep30f, 0x1p31f, -0x1p31f,
        -0x1.000002p31f, INFINITY, -INFINITY, NAN
    };
    static const int expected[] = {
        0, 0, 0, 0, 2, -2, 2, -2, 3, -3, 2147483520, INT_MAX, INT_MIN,
        INT_MIN, INT_MAX, INT_MIN, 0
    };
    for (unsigned i = 0; i < sizeof input / sizeof input[0]; ++i)
        if (nearest(input[i]) != expected[i]) return 1;
    int i = 5;
    return vcvtns_s32_f32(input[i++]) != -2 || i != 6;
}
#endif

int main(void)
{
#if defined(__aarch64__)
    int saved = fegetround();
    if (fesetround(FE_UPWARD) || check()) return 1;
    if (fesetround(FE_DOWNWARD) || check()) return 2;
    if (fesetround(saved)) return 3;
#elif __has_builtin(__builtin_neon_vcvtns_s32_f32)
#error Arm builtin should be target-specific
#endif
    puts("ok");
    return 0;
}
