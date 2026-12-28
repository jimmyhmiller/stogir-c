#ifndef _STOGIR_NMMINTRIN_H
#define _STOGIR_NMMINTRIN_H
#include <smmintrin.h>

__STOGIR_PACKED(_mm_cmpgt_epi64, pcmpgtq, __m128i)
__STOGIR_INTRIN unsigned _mm_crc32_u8(unsigned __x, unsigned char __y) {
    __asm__("crc32b %1,%0" : "+r"(__x) : "q"(__y));
    return __x;
}
__STOGIR_INTRIN unsigned _mm_crc32_u16(unsigned __x, unsigned short __y) {
    __asm__("crc32w %1,%0" : "+r"(__x) : "r"(__y));
    return __x;
}
__STOGIR_INTRIN unsigned _mm_crc32_u32(unsigned __x, unsigned __y) {
    __asm__("crc32l %1,%0" : "+r"(__x) : "r"(__y));
    return __x;
}
#ifdef __x86_64__
__STOGIR_INTRIN unsigned long long _mm_crc32_u64(unsigned long long __x, unsigned long long __y) {
    __asm__("crc32q %1,%0" : "+r"(__x) : "r"(__y));
    return __x;
}
#endif
#endif
