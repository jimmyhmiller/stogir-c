#define __STDC_WANT_IEC_60559_TYPES_EXT__ 1
#include <float.h>

#if !defined(FLT_MANT_DIG) || !defined(DBL_DIG) || !defined(LDBL_MAX)
#error missing basic floating point macros
#endif

#if defined(FLT_EVAL_METHOD) != (__STDC_VERSION__ >= 199901L) || \
    defined(DECIMAL_DIG) != (__STDC_VERSION__ >= 199901L)
#error C99 macro visibility
#endif

#if defined(FLT_DECIMAL_DIG) != (__STDC_VERSION__ >= 201112L) || \
    defined(DBL_TRUE_MIN) != (__STDC_VERSION__ >= 201112L) || \
    defined(LDBL_HAS_SUBNORM) != (__STDC_VERSION__ >= 201112L)
#error C11 macro visibility
#endif

#if __STDC_VERSION__ > 201710L
#if __STDC_VERSION_FLOAT_H__ != 202311L || !FLT_IS_IEC_60559 || \
    !DBL_IS_IEC_60559 || !LDBL_IS_IEC_60559 || !defined(FLT_SNAN)
#error C23 floating point macros
#endif
#elif defined(__STDC_VERSION_FLOAT_H__) || defined(FLT_IS_IEC_60559) || \
      defined(FLT_SNAN) || defined(FLT16_SNAN) || defined(FLT32_SNAN) || defined(FLT64_SNAN)
#error premature C23 macros
#endif

/* Extended type limits must also work when FLT_DECIMAL_DIG is hidden. */
#if FLT32_DECIMAL_DIG != 9 || FLT64_DECIMAL_DIG != 17 || FLT32X_DECIMAL_DIG != 17
#error extended type decimal digits
#endif

int float_versions;
