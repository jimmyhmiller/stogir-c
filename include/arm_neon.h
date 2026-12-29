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
typedef struct { uint8x16_t val[2]; } uint8x16x2_t;
typedef struct { uint8x16_t val[4]; } uint8x16x4_t;
typedef struct { uint16x8_t val[2]; } uint16x8x2_t;
typedef struct { uint32x4_t val[2]; } uint32x4x2_t;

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

__stogir_neon_inline uint8x8_t vld1_u8(const uint8_t *p)
{
    uint8x8_t r;
    __builtin_memcpy(&r, p, sizeof r);
    return r;
}
__stogir_neon_inline void vst1_u8(uint8_t *p, uint8x8_t x)
{ __builtin_memcpy(p, &x, sizeof x); }

// Interleave groups are consecutive registers. Expose every output to
// allocation and describe the memory read even when the pointer is reused.
__stogir_neon_inline uint16x8x2_t vld2q_u16(const uint16_t *p)
{
    uint16x8x2_t r;
    __asm__("ld2 {%0.8h, %1.8h}, [%2]"
            : "=w"(r.val[0]), "=w"(r.val[1]) : "r"(p) : "memory");
    return r;
}
__stogir_neon_inline uint8x16x4_t vld4q_u8(const uint8_t *p)
{
    uint8x16x4_t r;
    __asm__("ld4 {%0.16b, %1.16b, %2.16b, %3.16b}, [%4]"
            : "=w"(r.val[0]), "=w"(r.val[1]), "=w"(r.val[2]), "=w"(r.val[3])
            : "r"(p) : "memory");
    return r;
}

#define __stogir_neon_binary(name, type, op) \
    __stogir_neon_inline type name(type a, type b) \
    { type r; __asm__(op " %0.16b, %1.16b, %2.16b" : "=w"(r) : "w"(a), "w"(b)); return r; }
__stogir_neon_binary(veorq_u8, uint8x16_t, "eor")
__stogir_neon_binary(veorq_u64, uint64x2_t, "eor")
__stogir_neon_binary(vandq_u8, uint8x16_t, "and")
__stogir_neon_binary(vmulq_p8, poly8x16_t, "pmul")
#undef __stogir_neon_binary

// Use the packed comparison directly. The result has all bits set for
// equal lanes, and both inputs can stay in their allocated registers.
__stogir_neon_inline uint8x16_t vceqq_u8(uint8x16_t a, uint8x16_t b)
{
    return (uint8x16_t)(a == b);
}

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
    t __r; __asm__(op " %0.16b, %1.16b, %2" : "=w"(__r) : "w"((t)(a)), "i"(n)); __r; })
#define vshlq_n_u8(a, n) __stogir_shift8(uint8x16_t, a, n, "shl")
#define vshrq_n_u8(a, n) __stogir_shift8(uint8x16_t, a, n, "ushr")
#define vshrq_n_s8(a, n) __stogir_shift8(int8x16_t, a, n, "sshr")
#define vshrq_n_u64(a, n) __extension__ ({ \
    uint64x2_t __r; __asm__("ushr %0.2d, %1.2d, %2" : "=w"(__r) : "w"(a), "i"(n)); __r; })
#define vshrn_n_u16(a, n) __extension__ ({ \
    uint8x8_t __r; __asm__("shrn %0.8b, %1.8h, %2" : "=w"(__r) : "w"(a), "i"(n)); __r; })
#define vshrn_n_u32(a, n) __extension__ ({ \
    uint16x4_t __r; __asm__("shrn %0.4h, %1.4s, %2" : "=w"(__r) : "w"(a), "i"(n)); __r; })
#define vshrn_n_u64(a, n) __extension__ ({ \
    uint32x2_t __r; __asm__("shrn %0.2s, %1.2d, %2" : "=w"(__r) : "w"(a), "i"(n)); __r; })
#define vsli_n_u8(a, b, n) __extension__ ({ \
    uint8x8_t __r = (a); __asm__("sli %0.8b, %1.8b, %2" : "+w"(__r) : "w"(b), "i"(n)); __r; })
#define vsriq_n_u8(a, b, n) __extension__ ({ \
    uint8x16_t __r = (a); __asm__("sri %0.16b, %1.16b, %2" : "+w"(__r) : "w"(b), "i"(n)); __r; })
#define vextq_u16(a, b, n) __extension__ ({ \
    uint16x8_t __r; __asm__("ext %0.16b, %1.16b, %2.16b, %3" \
        : "=w"(__r) : "w"(a), "w"(b), "i"(2 * (n))); __r; })
#define vextq_u64(a, b, n) __extension__ ({ \
    uint64x2_t __r; __asm__("ext %0.16b, %1.16b, %2.16b, %3" \
        : "=w"(__r) : "w"(a), "w"(b), "i"(8 * (n))); __r; })
#define vget_lane_u64(a, n) ((uint64_t)(a)[n])
#define vreinterpret_u64_u8(a) ((uint64x1_t)(a))
#define vreinterpretq_u16_u8(a) ((uint16x8_t)(a))
#define vreinterpretq_s16_u16(a) ((int16x8_t)(a))
#define vreinterpretq_u64_u16(a) ((uint64x2_t)(a))
#define vreinterpretq_u8_u16(a) ((uint8x16_t)(a))
#define vreinterpretq_u32_u64(a) ((uint32x4_t)(a))
#define vreinterpretq_u64_u32(a) ((uint64x2_t)(a))
#define vreinterpretq_u8_u64(a) ((uint8x16_t)(a))
#define vgetq_lane_u64(a, n) ((uint64_t)(a)[n])
#define vreinterpretq_u64_u8(a) ((uint64x2_t)(a))
#define vreinterpretq_p64_u64(a) ((poly64x2_t)(a))

__stogir_neon_inline uint8x16_t vqtbl1q_u8(uint8x16_t a, uint8x16_t i)
{
    uint8x16_t r;
    __asm__("tbl %0.16b, {%1.16b}, %2.16b" : "=w"(r) : "w"(a), "w"(i));
    return r;
}

__stogir_neon_inline uint8x16_t vqtbl2q_u8(uint8x16x2_t table, uint8x16_t index)
{
    uint8x16_t r;
    __asm__("tbl %0.16b, {%1.16b, %2.16b}, %3.16b"
            : "=w"(r) : "w"(table.val[0]), "w"(table.val[1]), "w"(index));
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

#define vreinterpretq_u8_s8(a) ((uint8x16_t)(a))
#define vreinterpretq_s8_u8(a) ((int8x16_t)(a))
#define vreinterpretq_u32_u8(a) ((uint32x4_t)(a))
#define vreinterpretq_u8_u32(a) ((uint8x16_t)(a))
#define vreinterpretq_p64_u8(a) ((poly64x2_t)(a))
#define vreinterpretq_u8_p128(a) ((uint8x16_t)vreinterpretq_u64_p128(a))
#define vgetq_lane_u32(a, n) ((uint32_t)(a)[n])
#define vgetq_lane_p64(a, n) ((poly64_t)(a)[n])
#define vsetq_lane_u32(x, a, n) __extension__ ({ \
    uint32x4_t __r = (a); __r[n] = (x); __r; })
#define vextq_u8(a, b, n) __extension__ ({ \
    uint8x16_t __r; __asm__("ext %0.16b, %1.16b, %2.16b, %3" \
        : "=w"(__r) : "w"(a), "w"(b), "i"(n)); __r; })
#define vqshlq_n_u32(a, n) __extension__ ({ \
    uint32x4_t __r; __asm__("uqshl %0.4s, %1.4s, %2" \
        : "=w"(__r) : "w"(a), "i"(n)); __r; })

#define __stogir_neon_dup(name, type, scalar, arrangement) \
    __stogir_neon_inline type name(scalar x) \
    { type r; __asm__("dup %0." arrangement ", %w1" : "=w"(r) : "r"(x)); return r; }
__stogir_neon_dup(vdupq_n_s8, int8x16_t, int8_t, "16b")
__stogir_neon_dup(vdupq_n_s16, int16x8_t, int16_t, "8h")
__stogir_neon_dup(vdupq_n_u16, uint16x8_t, uint16_t, "8h")
__stogir_neon_dup(vdupq_n_s32, int32x4_t, int32_t, "4s")
__stogir_neon_dup(vdupq_n_u32, uint32x4_t, uint32_t, "4s")
__stogir_neon_dup(vdup_n_u32, uint32x2_t, uint32_t, "2s")
#undef __stogir_neon_dup
__stogir_neon_inline uint64x2_t vdupq_n_u64(uint64_t x)
{ return (uint64x2_t){x, x}; }

__stogir_neon_inline uint8x8_t vget_low_u8(uint8x16_t x)
{ return __builtin_shufflevector(x, x, 0, 1, 2, 3, 4, 5, 6, 7); }
__stogir_neon_inline uint8x8_t vget_high_u8(uint8x16_t x)
{ return __builtin_shufflevector(x, x, 8, 9, 10, 11, 12, 13, 14, 15); }
__stogir_neon_inline uint16x4_t vget_low_u16(uint16x8_t x)
{ return __builtin_shufflevector(x, x, 0, 1, 2, 3); }
__stogir_neon_inline uint16x4_t vget_high_u16(uint16x8_t x)
{ return __builtin_shufflevector(x, x, 4, 5, 6, 7); }
__stogir_neon_inline uint32x2_t vget_low_u32(uint32x4_t x)
{ return __builtin_shufflevector(x, x, 0, 1); }
__stogir_neon_inline uint32x2_t vget_high_u32(uint32x4_t x)
{ return __builtin_shufflevector(x, x, 2, 3); }
__stogir_neon_inline uint16x8_t vaddq_u16(uint16x8_t a, uint16x8_t b)
{ return a + b; }
__stogir_neon_inline uint16x8_t vsubq_u16(uint16x8_t a, uint16x8_t b)
{ return a - b; }
__stogir_neon_inline uint64x2_t vaddq_u64(uint64x2_t a, uint64x2_t b)
{ return a + b; }
__stogir_neon_inline uint32x4_t vmulq_u32(uint32x4_t a, uint32x4_t b)
{ return a * b; }
__stogir_neon_inline uint32x2_t vmovn_u64(uint64x2_t a)
{
    uint32x2_t r;
    __asm__("xtn %0.2s, %1.2d" : "=w"(r) : "w"(a));
    return r;
}
__stogir_neon_inline uint16x8_t vuzp2q_u16(uint16x8_t a, uint16x8_t b)
{
    uint16x8_t r;
    __asm__("uzp2 %0.8h, %1.8h, %2.8h" : "=w"(r) : "w"(a), "w"(b));
    return r;
}
__stogir_neon_inline uint32x4x2_t vuzpq_u32(uint32x4_t a, uint32x4_t b)
{
    uint32x4x2_t r;
    __asm__("uzp1 %0.4s, %1.4s, %2.4s" : "=w"(r.val[0]) : "w"(a), "w"(b));
    __asm__("uzp2 %0.4s, %1.4s, %2.4s" : "=w"(r.val[1]) : "w"(a), "w"(b));
    return r;
}
__stogir_neon_inline uint16x8_t vcgtzq_s16(int16x8_t a)
{
    uint16x8_t r;
    __asm__("cmgt %0.8h, %1.8h, #0" : "=w"(r) : "w"(a));
    return r;
}
__stogir_neon_inline uint16x8_t vtstq_u16(uint16x8_t a, uint16x8_t b)
{
    uint16x8_t r;
    __asm__("cmtst %0.8h, %1.8h, %2.8h" : "=w"(r) : "w"(a), "w"(b));
    return r;
}
__stogir_neon_inline uint16x8_t vmaxq_u16(uint16x8_t a, uint16x8_t b)
{
    uint16x8_t r;
    __asm__("umax %0.8h, %1.8h, %2.8h" : "=w"(r) : "w"(a), "w"(b));
    return r;
}
__stogir_neon_inline uint32x4_t vaddq_u32(uint32x4_t a, uint32x4_t b)
{ return a + b; }
__stogir_neon_inline uint32x4_t vorrq_u32(uint32x4_t a, uint32x4_t b)
{ return a | b; }
__stogir_neon_inline uint32x4_t vminq_u32(uint32x4_t a, uint32x4_t b)
{
    uint32x4_t r;
    __asm__("umin %0.4s, %1.4s, %2.4s" : "=w"(r) : "w"(a), "w"(b));
    return r;
}
__stogir_neon_inline uint8x16_t vbslq_u8(uint8x16_t m, uint8x16_t a, uint8x16_t b)
{
    __asm__("bsl %0.16b, %1.16b, %2.16b" : "+w"(m) : "w"(a), "w"(b));
    return m;
}
__stogir_neon_inline uint16x8_t vbslq_u16(uint16x8_t m, uint16x8_t a, uint16x8_t b)
{ return (uint16x8_t)vbslq_u8((uint8x16_t)m, (uint8x16_t)a, (uint8x16_t)b); }
__stogir_neon_inline int16x8_t vqaddq_s16(int16x8_t a, int16x8_t b)
{
    int16x8_t r;
    __asm__("sqadd %0.8h, %1.8h, %2.8h" : "=w"(r) : "w"(a), "w"(b));
    return r;
}
__stogir_neon_inline uint32_t vaddvq_u32(uint32x4_t a)
{
    uint32_t r;
    __asm__("addv %s0, %1.4s" : "=w"(r) : "w"(a));
    return r;
}
__stogir_neon_inline uint32_t vminvq_u32(uint32x4_t a)
{
    uint32_t r;
    __asm__("uminv %s0, %1.4s" : "=w"(r) : "w"(a));
    return r;
}

#define __stogir_neon_widen(suffix, dst, full, half, wide, lo, both) \
    __stogir_neon_inline dst vpaddlq_##suffix(full a) \
    { dst r; __asm__("uaddlp %0." wide ", %1." both : "=w"(r) : "w"(a)); return r; } \
    __stogir_neon_inline dst vpadalq_##suffix(dst x, full a) \
    { __asm__("uadalp %0." wide ", %1." both : "+w"(x) : "w"(a)); return x; } \
    __stogir_neon_inline dst vaddw_##suffix(dst x, half a) \
    { dst r; __asm__("uaddw %0." wide ", %1." wide ", %2." lo : "=w"(r) : "w"(x), "w"(a)); return r; } \
    __stogir_neon_inline dst vaddw_high_##suffix(dst x, full a) \
    { dst r; __asm__("uaddw2 %0." wide ", %1." wide ", %2." both : "=w"(r) : "w"(x), "w"(a)); return r; } \
    __stogir_neon_inline dst vmlal_##suffix(dst x, half a, half b) \
    { __asm__("umlal %0." wide ", %1." lo ", %2." lo : "+w"(x) : "w"(a), "w"(b)); return x; } \
    __stogir_neon_inline dst vmlal_high_##suffix(dst x, full a, full b) \
    { __asm__("umlal2 %0." wide ", %1." both ", %2." both : "+w"(x) : "w"(a), "w"(b)); return x; }
__stogir_neon_widen(u8, uint16x8_t, uint8x16_t, uint8x8_t, "8h", "8b", "16b")
__stogir_neon_widen(u16, uint32x4_t, uint16x8_t, uint16x4_t, "4s", "4h", "8h")
__stogir_neon_widen(u32, uint64x2_t, uint32x4_t, uint32x2_t, "2d", "2s", "4s")
#undef __stogir_neon_widen

__stogir_neon_inline uint32x4_t vdotq_u32(uint32x4_t x, uint8x16_t a, uint8x16_t b)
{
    __asm__(".arch_extension dotprod\nudot %0.4s, %1.16b, %2.16b" : "+w"(x) : "w"(a), "w"(b));
    return x;
}
__stogir_neon_inline int32x4_t vdotq_s32(int32x4_t x, int8x16_t a, int8x16_t b)
{
    __asm__(".arch_extension dotprod\nsdot %0.4s, %1.16b, %2.16b" : "+w"(x) : "w"(a), "w"(b));
    return x;
}
__stogir_neon_inline uint8x16_t veor3q_u8(uint8x16_t a, uint8x16_t b, uint8x16_t c)
{
    uint8x16_t r;
    __asm__(".arch_extension sha3\neor3 %0.16b, %1.16b, %2.16b, %3.16b"
            : "=w"(r) : "w"(a), "w"(b), "w"(c));
    return r;
}
#undef __stogir_neon_inline
#endif
