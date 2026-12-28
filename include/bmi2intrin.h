#ifndef _STOGIR_BMI2INTRIN_H
#define _STOGIR_BMI2INTRIN_H
#include <__stogir_x86.h>

// The instruction reads only the low byte of the index. An index at
// least as large as the operand width leaves every bit in place.
__STOGIR_INTRIN unsigned _bzhi_u32(unsigned __x, unsigned __index) {
    unsigned __n = (unsigned char)__index;
    return __n >= 32 ? __x : __x & ((1u << __n) - 1u);
}
#ifdef __x86_64__
__STOGIR_INTRIN unsigned long long _bzhi_u64(unsigned long long __x, unsigned __index) {
    unsigned __n = (unsigned char)__index;
    return __n >= 64 ? __x : __x & ((1ull << __n) - 1ull);
}
#endif
#endif
