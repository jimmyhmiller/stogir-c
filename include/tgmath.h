#ifndef _STOGIR_TGMATH_H
#define _STOGIR_TGMATH_H

#include <math.h>
#include <complex.h>

/* The builtin selects the prototype from the varying parameters.
   A common pointer, exponent or direction parameter does not affect
   the choice. Each argument expression appears just once. */
#define __STOGIR_REAL(fn, ...) __builtin_tgmath(fn##f, (fn), fn##l, __VA_ARGS__)
#define __STOGIR_BOTH(fn, cn, ...) \
    __builtin_tgmath(fn##f, (fn), fn##l, cn##f, (cn), cn##l, __VA_ARGS__)

#define acos(x) __STOGIR_BOTH(acos, cacos, x)
#define asin(x) __STOGIR_BOTH(asin, casin, x)
#define atan(x) __STOGIR_BOTH(atan, catan, x)
#define acosh(x) __STOGIR_BOTH(acosh, cacosh, x)
#define asinh(x) __STOGIR_BOTH(asinh, casinh, x)
#define atanh(x) __STOGIR_BOTH(atanh, catanh, x)
#define cos(x) __STOGIR_BOTH(cos, ccos, x)
#define sin(x) __STOGIR_BOTH(sin, csin, x)
#define tan(x) __STOGIR_BOTH(tan, ctan, x)
#define cosh(x) __STOGIR_BOTH(cosh, ccosh, x)
#define sinh(x) __STOGIR_BOTH(sinh, csinh, x)
#define tanh(x) __STOGIR_BOTH(tanh, ctanh, x)
#define exp(x) __STOGIR_BOTH(exp, cexp, x)
#define log(x) __STOGIR_BOTH(log, clog, x)
#define pow(x, y) __STOGIR_BOTH(pow, cpow, x, y)
#define sqrt(x) __STOGIR_BOTH(sqrt, csqrt, x)
#define fabs(x) __STOGIR_BOTH(fabs, cabs, x)

#define atan2(x, y) __STOGIR_REAL(atan2, x, y)
#define cbrt(x) __STOGIR_REAL(cbrt, x)
#define ceil(x) __STOGIR_REAL(ceil, x)
#define copysign(x, y) __STOGIR_REAL(copysign, x, y)
#define erf(x) __STOGIR_REAL(erf, x)
#define erfc(x) __STOGIR_REAL(erfc, x)
#define exp2(x) __STOGIR_REAL(exp2, x)
#define expm1(x) __STOGIR_REAL(expm1, x)
#define fdim(x, y) __STOGIR_REAL(fdim, x, y)
#define floor(x) __STOGIR_REAL(floor, x)
#define fma(x, y, z) __STOGIR_REAL(fma, x, y, z)
#define fmax(x, y) __STOGIR_REAL(fmax, x, y)
#define fmin(x, y) __STOGIR_REAL(fmin, x, y)
#define fmod(x, y) __STOGIR_REAL(fmod, x, y)
#define frexp(x, y) __STOGIR_REAL(frexp, x, y)
#define hypot(x, y) __STOGIR_REAL(hypot, x, y)
#define ilogb(x) __STOGIR_REAL(ilogb, x)
#define ldexp(x, y) __STOGIR_REAL(ldexp, x, y)
#define lgamma(x) __STOGIR_REAL(lgamma, x)
#define llrint(x) __STOGIR_REAL(llrint, x)
#define llround(x) __STOGIR_REAL(llround, x)
#define log10(x) __STOGIR_REAL(log10, x)
#define log1p(x) __STOGIR_REAL(log1p, x)
#define log2(x) __STOGIR_REAL(log2, x)
#define logb(x) __STOGIR_REAL(logb, x)
#define lrint(x) __STOGIR_REAL(lrint, x)
#define lround(x) __STOGIR_REAL(lround, x)
#define nearbyint(x) __STOGIR_REAL(nearbyint, x)
#define nextafter(x, y) __STOGIR_REAL(nextafter, x, y)
#define nexttoward(x, y) __STOGIR_REAL(nexttoward, x, y)
#define remainder(x, y) __STOGIR_REAL(remainder, x, y)
#define remquo(x, y, z) __STOGIR_REAL(remquo, x, y, z)
#define rint(x) __STOGIR_REAL(rint, x)
#define round(x) __STOGIR_REAL(round, x)
#define scalbn(x, y) __STOGIR_REAL(scalbn, x, y)
#define scalbln(x, y) __STOGIR_REAL(scalbln, x, y)
#define tgamma(x) __STOGIR_REAL(tgamma, x)
#define trunc(x) __STOGIR_REAL(trunc, x)

#define carg(x) __STOGIR_REAL(carg, x)
#define cimag(x) __STOGIR_REAL(cimag, x)
#define conj(x) __STOGIR_REAL(conj, x)
#define cproj(x) __STOGIR_REAL(cproj, x)
#define creal(x) __STOGIR_REAL(creal, x)

#endif
