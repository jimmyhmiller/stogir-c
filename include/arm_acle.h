#ifndef _STOGIR_ARM_ACLE_H
#define _STOGIR_ARM_ACLE_H

#if !defined(__aarch64__)
#error "AArch64 required"
#endif

#include <stdint.h>

// The CRC instructions operate on general registers, including in
// a function built for CRC support behind a runtime feature check.
#define __stogir_crc(name, type, op, operand) \
    static __inline__ __attribute__((__always_inline__, __unused__)) \
    uint32_t name(uint32_t acc, type x) \
    { \
        uint32_t result; \
        __asm__(".arch_extension crc\n" op " %w0, %w1, " operand \
                : "=r"(result) : "r"(acc), "r"(x)); \
        return result; \
    }
__stogir_crc(__crc32b,  uint8_t,  "crc32b",  "%w2")
__stogir_crc(__crc32h,  uint16_t, "crc32h",  "%w2")
__stogir_crc(__crc32w,  uint32_t, "crc32w",  "%w2")
__stogir_crc(__crc32d,  uint64_t, "crc32x",  "%2")
__stogir_crc(__crc32cb, uint8_t,  "crc32cb", "%w2")
__stogir_crc(__crc32ch, uint16_t, "crc32ch", "%w2")
__stogir_crc(__crc32cw, uint32_t, "crc32cw", "%w2")
__stogir_crc(__crc32cd, uint64_t, "crc32cx", "%2")
#undef __stogir_crc

#endif
