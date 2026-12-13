#ifndef _STOGIR_CPUID_H
#define _STOGIR_CPUID_H

#if !defined(__i386__) && !defined(__x86_64__)
#error "cpuid requires x86"
#endif

/* Leaf 1, ECX and EDX. */
#define bit_SSE3        (1u << 0)
#define bit_PCLMUL      (1u << 1)
#define bit_SSSE3       (1u << 9)
#define bit_FMA         (1u << 12)
#define bit_CMPXCHG16B  (1u << 13)
#define bit_SSE4_1      (1u << 19)
#define bit_SSE4_2      (1u << 20)
#define bit_MOVBE       (1u << 22)
#define bit_POPCNT      (1u << 23)
#define bit_AES         (1u << 25)
#define bit_XSAVE       (1u << 26)
#define bit_OSXSAVE     (1u << 27)
#define bit_AVX         (1u << 28)
#define bit_F16C        (1u << 29)
#define bit_RDRND       (1u << 30)
#define bit_CMPXCHG8B   (1u << 8)
#define bit_CMOV        (1u << 15)
#define bit_MMX         (1u << 23)
#define bit_FXSAVE      (1u << 24)
#define bit_SSE         (1u << 25)
#define bit_SSE2        (1u << 26)

/* Leaf 7, subleaf 0, EBX and ECX. */
#define bit_FSGSBASE    (1u << 0)
#define bit_BMI         (1u << 3)
#define bit_AVX2        (1u << 5)
#define bit_BMI2        (1u << 8)
#define bit_AVX512F     (1u << 16)
#define bit_AVX512DQ    (1u << 17)
#define bit_RDSEED      (1u << 18)
#define bit_ADX         (1u << 19)
#define bit_AVX512IFMA  (1u << 21)
#define bit_CLFLUSHOPT  (1u << 23)
#define bit_CLWB        (1u << 24)
#define bit_AVX512PF    (1u << 26)
#define bit_AVX512ER    (1u << 27)
#define bit_AVX512CD    (1u << 28)
#define bit_SHA         (1u << 29)
#define bit_AVX512BW    (1u << 30)
#define bit_AVX512VL    (1u << 31)
#define bit_AVX512VBMI  (1u << 1)
#define bit_AVX512VBMI2 (1u << 6)
#define bit_GFNI        (1u << 8)
#define bit_VAES        (1u << 9)
#define bit_VPCLMULQDQ  (1u << 10)
#define bit_AVX512VNNI  (1u << 11)
#define bit_AVX512BITALG (1u << 12)
#define bit_AVX512VPOPCNTDQ (1u << 14)

/* Extended leaf 0x80000001. */
#define bit_LAHF_LM     (1u << 0)
#define bit_ABM         (1u << 5)
#define bit_LZCNT       bit_ABM
#define bit_SSE4a       (1u << 6)
#define bit_XOP         (1u << 11)
#define bit_FMA4        (1u << 16)
#define bit_MMXEXT      (1u << 22)
#define bit_LM          (1u << 29)
#define bit_3DNOWP      (1u << 30)
#define bit_3DNOW       (1u << 31)

#define __cpuid_count(__leaf, __subleaf, __a, __b, __c, __d)             \
    __asm__ __volatile__("cpuid"                                          \
        : "=a"(__a), "=b"(__b), "=c"(__c), "=d"(__d)                      \
        : "0"((unsigned)(__leaf)), "2"((unsigned)(__subleaf)))
#define __cpuid(__leaf, __a, __b, __c, __d) \
    __cpuid_count(__leaf, 0, __a, __b, __c, __d)

static inline unsigned __get_cpuid_max(unsigned __range, unsigned *__vendor)
{
#ifdef __i386__
    /* Check whether the ID flag can be changed. Leave EFLAGS intact. */
    unsigned __flags, __tmp;
    __asm__ __volatile__("pushfl\n\tpopl %0\n\tmovl %0,%1\n\t"
                         "xorl $0x200000,%1\n\tpushl %1\n\tpopfl\n\t"
                         "pushfl\n\tpopl %1\n\tpushl %0\n\tpopfl"
                         : "=&r"(__flags), "=&r"(__tmp) : : "cc");
    if (((__tmp ^ __flags) & (1u << 21)) == 0) return 0;
#endif
    unsigned __a, __b, __c, __d;
    __cpuid(__range, __a, __b, __c, __d);
    if (__vendor) *__vendor = __b;
    return __a;
}

static inline int __get_cpuid_count(unsigned __leaf, unsigned __subleaf,
                                    unsigned *__a, unsigned *__b,
                                    unsigned *__c, unsigned *__d)
{
    unsigned __limit = __get_cpuid_max(__leaf & 0x80000000u, 0);
    if (!__limit || __leaf > __limit) return 0;
    __cpuid_count(__leaf, __subleaf, *__a, *__b, *__c, *__d);
    return 1;
}

static inline int __get_cpuid(unsigned __leaf, unsigned *__a, unsigned *__b,
                              unsigned *__c, unsigned *__d)
{
    return __get_cpuid_count(__leaf, 0, __a, __b, __c, __d);
}

static inline void __cpuidex(int __info[4], int __leaf, int __subleaf)
{
    __cpuid_count(__leaf, __subleaf, __info[0], __info[1], __info[2], __info[3]);
}
#endif
