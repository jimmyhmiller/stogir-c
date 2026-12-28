#ifndef _STOGIR_IMMINTRIN_H
#define _STOGIR_IMMINTRIN_H
#include <nmmintrin.h>
#include <wmmintrin.h>
#include <avxintrin.h>
#include <avx2intrin.h>
#include <bmi2intrin.h>

__STOGIR_INTRIN int _mm_popcnt_u32(unsigned __a) { return __builtin_popcount(__a); }
#ifdef __x86_64__
__STOGIR_INTRIN long long _mm_popcnt_u64(unsigned long long __a) { return __builtin_popcountll(__a); }
#endif
#endif
