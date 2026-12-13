#ifndef _STOGIR_X86INTRIN_H
#define _STOGIR_X86INTRIN_H
#include <immintrin.h>

__STOGIR_INTRIN unsigned long long __rdtsc(void) {
    unsigned __lo, __hi;
    __asm__ __volatile__("rdtsc" : "=a"(__lo), "=d"(__hi));
    return ((unsigned long long)__hi << 32) | __lo;
}
#endif
