#ifndef _STOGIR_ARM_NEON_H
#define _STOGIR_ARM_NEON_H

#if !defined(__aarch64__)
#error "AArch64 Advanced SIMD required"
#endif

#include <stdint.h>

#define __stogir_neon_vec(t, n, bytes) typedef t n __attribute__((__vector_size__(bytes)))
#define __stogir_neon_pair(t, prefix, lo, hi) \
    __stogir_neon_vec(t, prefix##x##lo##_t, 8); \
    __stogir_neon_vec(t, prefix##x##hi##_t, 16)
__stogir_neon_pair(int8_t, int8, 8, 16);
__stogir_neon_pair(uint8_t, uint8, 8, 16);
__stogir_neon_pair(int16_t, int16, 4, 8);
__stogir_neon_pair(uint16_t, uint16, 4, 8);
__stogir_neon_pair(int32_t, int32, 2, 4);
__stogir_neon_pair(uint32_t, uint32, 2, 4);
__stogir_neon_pair(int64_t, int64, 1, 2);
__stogir_neon_pair(uint64_t, uint64, 1, 2);
__stogir_neon_pair(float, float32, 2, 4);
__stogir_neon_pair(double, float64, 1, 2);
#undef __stogir_neon_vec
#undef __stogir_neon_pair

typedef uint8_t poly8_t;
typedef uint64_t poly64_t;
typedef unsigned __int128 poly128_t;
typedef uint8x16_t poly8x16_t;
typedef uint64x2_t poly64x2_t;
typedef struct { uint8x8_t val[2]; } uint8x8x2_t;

#define __stogir_neon_inline static __inline__ __attribute__((__always_inline__, __unused__))

__stogir_neon_inline int32_t vcvtns_s32_f32(float x)
{
    return __builtin_neon_vcvtns_s32_f32(x);
}

// Structure loads and stores accept unaligned pointers and do not alias
// through a differently typed vector lvalue.
#define __stogir_neon_io(suffix, type, scalar) \
    __stogir_neon_inline type vld1q_##suffix(const scalar *p) \
    { type x; __builtin_memcpy(&x, p, sizeof x); return x; } \
    __stogir_neon_inline void vst1q_##suffix(scalar *p, type x) \
    { __builtin_memcpy(p, &x, sizeof x); }
__stogir_neon_io(u8, uint8x16_t, uint8_t)
__stogir_neon_io(u16, uint16x8_t, uint16_t)
__stogir_neon_io(u32, uint32x4_t, uint32_t)
__stogir_neon_io(u64, uint64x2_t, uint64_t)
__stogir_neon_io(s8, int8x16_t, int8_t)
__stogir_neon_io(s16, int16x8_t, int16_t)
__stogir_neon_io(s32, int32x4_t, int32_t)
__stogir_neon_io(s64, int64x2_t, int64_t)
__stogir_neon_io(f32, float32x4_t, float)
__stogir_neon_io(f64, float64x2_t, double)
#undef __stogir_neon_io

#define __stogir_neon_binary(name, type, op) \
    __stogir_neon_inline type name(type a, type b) \
    { type r; __asm__(op " %0.16b, %1.16b, %2.16b" : "=w"(r) : "w"(a), "w"(b)); return r; }
__stogir_neon_binary(veorq_u8, uint8x16_t, "eor")
__stogir_neon_binary(veorq_u64, uint64x2_t, "eor")
__stogir_neon_binary(vandq_u8, uint8x16_t, "and")
__stogir_neon_binary(vceqq_u8, uint8x16_t, "cmeq")
__stogir_neon_binary(vmulq_p8, poly8x16_t, "pmul")
#undef __stogir_neon_binary

__stogir_neon_inline uint8x16_t vdupq_n_u8(uint8_t a)
{
    uint8x16_t r;
    __asm__("dup %0.16b, %w1" : "=w"(r) : "r"(a));
    return r;
}

__stogir_neon_inline uint64x1_t vmov_n_u64(uint64_t a)
{
    return (uint64x1_t){a};
}

__stogir_neon_inline uint64x2_t vcombine_u64(uint64x1_t lo, uint64x1_t hi)
{
    return (uint64x2_t){lo[0], hi[0]};
}

__stogir_neon_inline uint16x8_t vrev32q_u16(uint16x8_t a)
{
    uint16x8_t r;
    __asm__("rev32 %0.8h, %1.8h" : "=w"(r) : "w"(a));
    return r;
}

__stogir_neon_inline int8_t vminvq_s8(int8x16_t a)
{
    int8_t r;
    __asm__("sminv %b0, %1.16b" : "=w"(r) : "w"(a));
    return r;
}

__stogir_neon_inline uint8x16_t vqtbx1q_u8(uint8x16_t base, uint8x16_t table,
                                          uint8x16_t index)
{
    __asm__("tbx %0.16b, {%1.16b}, %2.16b" : "+w"(base) : "w"(table), "w"(index));
    return base;
}

#define __stogir_shift8(t, a, n, op) __extension__ ({ \
    t __r; __asm__(op " %0.16b, %1.16b, #%2" : "=w"(__r) : "w"((t)(a)), "i"(n)); __r; })
#define vshlq_n_u8(a, n) __stogir_shift8(uint8x16_t, a, n, "shl")
#define vshrq_n_u8(a, n) __stogir_shift8(uint8x16_t, a, n, "ushr")
#define vshrq_n_s8(a, n) __stogir_shift8(int8x16_t, a, n, "sshr")
#define vextq_u64(a, b, n) __extension__ ({ \
    uint64x2_t __r; __asm__("ext %0.16b, %1.16b, %2.16b, #%3" \
        : "=w"(__r) : "w"(a), "w"(b), "i"(8 * (n))); __r; })
#define vgetq_lane_u64(a, n) ((uint64_t)(a)[n])
#define vreinterpretq_u64_u8(a) ((uint64x2_t)(a))
#define vreinterpretq_p64_u64(a) ((poly64x2_t)(a))

__stogir_neon_inline uint8x16_t vqtbl1q_u8(uint8x16_t a, uint8x16_t i)
{
    uint8x16_t r;
    __asm__("tbl %0.16b, {%1.16b}, %2.16b" : "=w"(r) : "w"(a), "w"(i));
    return r;
}

__stogir_neon_inline poly128_t vmull_p64(poly64_t a, poly64_t b)
{
    poly128_t r;
    __asm__(".arch_extension crypto\npmull %0.1q, %1.1d, %2.1d" : "=w"(r) : "w"(a), "w"(b));
    return r;
}

__stogir_neon_inline poly128_t vmull_high_p64(poly64x2_t a, poly64x2_t b)
{
    poly128_t r;
    __asm__(".arch_extension crypto\npmull2 %0.1q, %1.2d, %2.2d" : "=w"(r) : "w"(a), "w"(b));
    return r;
}

__stogir_neon_inline uint64x2_t vreinterpretq_u64_p128(poly128_t a)
{
    uint64x2_t r;
    __builtin_memcpy(&r, &a, sizeof r);
    return r;
}
#undef __stogir_neon_inline
#endif
