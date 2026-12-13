// Extended real-type builtin prototypes and binary16 runtime rounding.
#define __STDC_WANT_IEC_60559_TYPES_EXT__ 1
#include <float.h>
_Static_assert(FLT16_MANT_DIG == 11 && FLT16_MAX_EXP == 16, "binary16 limits");
_Static_assert(FLT16_TRUE_MIN == 0x1p-24f16, "binary16 subnormals");
typedef _Float16 H;
typedef union { H h; unsigned short bits; } Bits;
static volatile H arg = -3.25f16;
static volatile H three = 3, four = 4;
_Static_assert(__builtin_types_compatible_p(__typeof__(__builtin_frexpf16(0, (int *)0)), H));
_Static_assert(__builtin_types_compatible_p(__typeof__(__builtin_llroundf16(0)), long long));
_Static_assert(__builtin_types_compatible_p(__typeof__(__builtin_logf32(0)), _Float32));
_Static_assert(__builtin_types_compatible_p(__typeof__(__builtin_cosf64x(0)), _Float64x));

#ifdef FOLD
// Near ties need the bits below the output significand. The scale cases
// exercise the transition from normal to subnormal to signed zero.
static volatile H a = __builtin_cbrtf16(27);
static volatile H b = __builtin_scalbnf16(1.5f16, -24);
static volatile H c = __builtin_ldexpf16(-1.0f16, -25);
static volatile H d = __builtin_fmaf16(1.5f16, 3.0f16, -0.5f16);
static volatile _Float32 e = __builtin_sqrtf32(2);
static volatile _Float64 f = __builtin_acosf64(0);
#ifndef __i386__
static volatile _Float128 g = __builtin_sqrtf128(2);
static volatile _Float128 h = __builtin_fmaf128(0x1.0000000000000000000000000001p0f128,
                                                0x1.fffffffffffffffffffffffffffep-1f128, -1);
#endif
static long long round_neg = __builtin_llroundf32x(-100.5);
static int exponent = __builtin_ilogbf16(0x1p-24f16);
#endif

static unsigned raw(H x) { return (Bits){.h = x}.bits; }

int main(void) {
#ifdef FOLD
    if (a != 3 || raw(b) != 2 || raw(c) != 0x8000 || d != 4) return 1;
    if (e != 0x1.6a09e6p0f32 || f != 0x1.921fb54442d18p0f64) return 2;
#ifndef __i386__
    if (g != 0x1.6a09e667f3bcc908b2fb1366ea95p0f128 || h != -0x1p-224f128) return 3;
#endif
    if (round_neg != -101 || exponent != -24) return 4;
#endif
    struct { H before, whole, after; } out = { 13, 0, -17 };
    H part = __builtin_modff16(arg, &out.whole);
    if (out.before != 13 || out.after != -17 || out.whole != -3 || part != -0.25f16) return 5;
    int exp = 42, quot = 0;
    if (__builtin_frexpf16(arg, &exp) != -0.8125f16 || exp != 2) return 6;
    if (__builtin_remquof16(four, three, &quot) != 1 || quot != 1) return 7;
    if (__builtin_hypotf16(three, four) != 5 || __builtin_sqrtf16(four) != 2) return 8;
    if (__builtin_fmaf16(arg, four, three) != -10 || __builtin_ldexpf16(arg, 2) != -13) return 9;
    if (__builtin_llroundf16(arg) != -3 || __builtin_ilogbf16(arg) != 1) return 10;
    if (raw(__builtin_copysignf16(__builtin_fabsf16(arg), -0.0f16)) != raw(arg)) return 11;
    if (raw(__builtin_nextafterf16(0.0f16, -0.0f16)) != 0x8000) return 12;
    if (raw(__builtin_nextafterf16(-0.0f16, three)) != 1) return 13;
    if (raw(__builtin_nextafterf16(0.0f16, arg)) != 0x8001) return 14;
    for (unsigned i = 1; i <= 0x7c00; ++i) {
        H x = (Bits){.bits = i}.h;
        if (raw(__builtin_nextafterf16(x, 0)) != i - 1) return 15;
        if (raw(__builtin_nextafterf16(-x, 0)) != 0x8000 + i - 1) return 16;
        if (i != 0x7c00 && raw(__builtin_nextafterf16(x, __builtin_inff16())) != i + 1) return 17;
    }
    if (!__builtin_isnan(__builtin_nextafterf16(arg, __builtin_nanf16("")))) return 18;
    return 0;
}
