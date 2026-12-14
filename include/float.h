#ifndef _STOGIR_FLOAT_H
#define _STOGIR_FLOAT_H

#define FLT_RADIX 2
#define FLT_ROUNDS 1

#define FLT_MANT_DIG 24
#define FLT_DIG 6
#define FLT_MIN_EXP (-125)
#define FLT_MIN_10_EXP (-37)
#define FLT_MAX_EXP 128
#define FLT_MAX_10_EXP 38
#define FLT_MAX 3.40282346638528859812e+38F
#define FLT_EPSILON 1.19209289550781250000e-7F
#define FLT_MIN 1.17549435082228750797e-38F

#define DBL_MANT_DIG 53
#define DBL_DIG 15
#define DBL_MIN_EXP (-1021)
#define DBL_MIN_10_EXP (-307)
#define DBL_MAX_EXP 1024
#define DBL_MAX_10_EXP 308
#define DBL_MAX 1.79769313486231570815e+308
#define DBL_EPSILON 2.22044604925031308085e-16
#define DBL_MIN 2.22507385850720138309e-308

/* long double is the target's: the x87's 80 bits on x86-64, double on AArch64 macOS. */
#define LDBL_MANT_DIG __LDBL_MANT_DIG__
#define LDBL_DIG __LDBL_DIG__
#define LDBL_MIN_EXP __LDBL_MIN_EXP__
#define LDBL_MIN_10_EXP __LDBL_MIN_10_EXP__
#define LDBL_MAX_EXP __LDBL_MAX_EXP__
#define LDBL_MAX_10_EXP __LDBL_MAX_10_EXP__
#define LDBL_MAX __LDBL_MAX__
#define LDBL_EPSILON __LDBL_EPSILON__
#define LDBL_MIN __LDBL_MIN__

#if __STDC_VERSION__ >= 199901L
#define FLT_EVAL_METHOD __FLT_EVAL_METHOD__
#define DECIMAL_DIG __DECIMAL_DIG__
#endif

#if __STDC_VERSION__ >= 201112L
#define FLT_TRUE_MIN 1.40129846432481707092e-45F
#define FLT_DECIMAL_DIG 9
#define FLT_HAS_SUBNORM 1
#define DBL_TRUE_MIN 4.94065645841246544177e-324
#define DBL_DECIMAL_DIG 17
#define DBL_HAS_SUBNORM 1
#define LDBL_TRUE_MIN __LDBL_DENORM_MIN__
#define LDBL_DECIMAL_DIG __LDBL_DECIMAL_DIG__
#define LDBL_HAS_SUBNORM 1
#endif

#if __STDC_VERSION__ > 201710L
#define __STDC_VERSION_FLOAT_H__ 202311L
#define FLT_IS_IEC_60559 1
#define DBL_IS_IEC_60559 1
#define LDBL_IS_IEC_60559 1
#endif

#if __STDC_VERSION__ > 201710L || defined(__STDC_WANT_IEC_60559_BFP_EXT__)
#define FLT_NORM_MAX FLT_MAX
#define DBL_NORM_MAX DBL_MAX
#define LDBL_NORM_MAX LDBL_MAX
#ifndef INFINITY
#define INFINITY __builtin_inff()
#endif
#ifndef NAN
#define NAN __builtin_nanf("")
#endif
#define FLT_SNAN __builtin_nansf("")
#define DBL_SNAN __builtin_nans("")
#define LDBL_SNAN __builtin_nansl("")
#endif


/* IEC 60559 interchange and extended types. Use typed literals so
   generic selection and constant evaluation retain the requested type. */
#if defined(__STDC_WANT_IEC_60559_TYPES_EXT__)
#ifdef __FLT16_MANT_DIG__
#define FLT16_MANT_DIG __FLT16_MANT_DIG__
#define FLT16_DIG __FLT16_DIG__
#define FLT16_DECIMAL_DIG __FLT16_DECIMAL_DIG__
#define FLT16_MIN_EXP __FLT16_MIN_EXP__
#define FLT16_MIN_10_EXP __FLT16_MIN_10_EXP__
#define FLT16_MAX_EXP __FLT16_MAX_EXP__
#define FLT16_MAX_10_EXP __FLT16_MAX_10_EXP__
#define FLT16_MAX __FLT16_MAX__
#define FLT16_NORM_MAX __FLT16_NORM_MAX__
#define FLT16_EPSILON __FLT16_EPSILON__
#define FLT16_MIN __FLT16_MIN__
#define FLT16_TRUE_MIN __FLT16_DENORM_MIN__
#define FLT16_HAS_SUBNORM __FLT16_HAS_DENORM__
#if __STDC_VERSION__ > 201710L
#define FLT16_SNAN __builtin_nansf16("")
#endif
#endif
#define FLT32_MANT_DIG FLT_MANT_DIG
#define FLT32_DIG FLT_DIG
#define FLT32_DECIMAL_DIG __FLT_DECIMAL_DIG__
#define FLT32_MIN_EXP FLT_MIN_EXP
#define FLT32_MIN_10_EXP FLT_MIN_10_EXP
#define FLT32_MAX_EXP FLT_MAX_EXP
#define FLT32_MAX_10_EXP FLT_MAX_10_EXP
#define FLT32_MAX 0x1.fffffep127f32
#define FLT32_NORM_MAX FLT32_MAX
#define FLT32_EPSILON 0x1p-23f32
#define FLT32_MIN 0x1p-126f32
#define FLT32_TRUE_MIN 0x1p-149f32
#if __STDC_VERSION__ > 201710L
#define FLT32_SNAN __builtin_nansf32("")
#endif

#define FLT64_MANT_DIG DBL_MANT_DIG
#define FLT64_DIG DBL_DIG
#define FLT64_DECIMAL_DIG __DBL_DECIMAL_DIG__
#define FLT64_MIN_EXP DBL_MIN_EXP
#define FLT64_MIN_10_EXP DBL_MIN_10_EXP
#define FLT64_MAX_EXP DBL_MAX_EXP
#define FLT64_MAX_10_EXP DBL_MAX_10_EXP
#define FLT64_MAX 0x1.fffffffffffffp1023f64
#define FLT64_NORM_MAX FLT64_MAX
#define FLT64_EPSILON 0x1p-52f64
#define FLT64_MIN 0x1p-1022f64
#define FLT64_TRUE_MIN 0x1p-1074f64
#if __STDC_VERSION__ > 201710L
#define FLT64_SNAN __builtin_nansf64("")
#endif

#define FLT32X_MANT_DIG DBL_MANT_DIG
#define FLT32X_DIG DBL_DIG
#define FLT32X_DECIMAL_DIG __DBL_DECIMAL_DIG__
#define FLT32X_MIN_EXP DBL_MIN_EXP
#define FLT32X_MIN_10_EXP DBL_MIN_10_EXP
#define FLT32X_MAX_EXP DBL_MAX_EXP
#define FLT32X_MAX_10_EXP DBL_MAX_10_EXP
#define FLT32X_MAX 0x1.fffffffffffffp1023f32x
#define FLT32X_NORM_MAX FLT32X_MAX
#define FLT32X_EPSILON 0x1p-52f32x
#define FLT32X_MIN 0x1p-1022f32x
#define FLT32X_TRUE_MIN 0x1p-1074f32x
#if __STDC_VERSION__ > 201710L
#define FLT32X_SNAN __builtin_nansf32x("")
#endif

#if __LDBL_MANT_DIG__ == 64
#define FLT64X_MANT_DIG LDBL_MANT_DIG
#define FLT64X_DIG LDBL_DIG
#define FLT64X_DECIMAL_DIG __LDBL_DECIMAL_DIG__
#define FLT64X_MIN_EXP LDBL_MIN_EXP
#define FLT64X_MIN_10_EXP LDBL_MIN_10_EXP
#define FLT64X_MAX_EXP LDBL_MAX_EXP
#define FLT64X_MAX_10_EXP LDBL_MAX_10_EXP
#define FLT64X_MAX 0x1.fffffffffffffffep16383f64x
#define FLT64X_NORM_MAX FLT64X_MAX
#define FLT64X_EPSILON 0x1p-63f64x
#define FLT64X_MIN 0x1p-16382f64x
#define FLT64X_TRUE_MIN 0x1p-16445f64x
#if __STDC_VERSION__ > 201710L
#define FLT64X_SNAN __builtin_nansf64x("")
#endif
#endif

#if defined(__x86_64__) || defined(__i386__)
#define FLT128_MANT_DIG 113
#define FLT128_DIG 33
#define FLT128_DECIMAL_DIG 36
#define FLT128_MIN_EXP (-16381)
#define FLT128_MIN_10_EXP (-4931)
#define FLT128_MAX_EXP 16384
#define FLT128_MAX_10_EXP 4932
#define FLT128_MAX 0x1.ffffffffffffffffffffffffffffp16383f128
#define FLT128_NORM_MAX FLT128_MAX
#define FLT128_EPSILON 0x1p-112f128
#define FLT128_MIN 0x1p-16382f128
#define FLT128_TRUE_MIN 0x1p-16494f128
#if __STDC_VERSION__ > 201710L
#define FLT128_SNAN __builtin_nansf128("")
#endif
#endif
#endif

#endif
