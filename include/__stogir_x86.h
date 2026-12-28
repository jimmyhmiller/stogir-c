#ifndef __STOGIR_X86_H
#define __STOGIR_X86_H
#if !defined(__i386__) && !defined(__x86_64__)
#error These intrinsics require an x86 target
#endif

#define __STOGIR_INTRIN static __inline__ __attribute__((__always_inline__, __unused__))
#define __STOGIR_VEC(T, N) T __attribute__((__vector_size__(N), __may_alias__))
typedef __STOGIR_VEC(signed char, 16) __stogir_i8;
typedef __STOGIR_VEC(unsigned char, 16) __stogir_u8;
typedef __STOGIR_VEC(short, 16) __stogir_i16;
typedef __STOGIR_VEC(unsigned short, 16) __stogir_u16;
typedef __STOGIR_VEC(int, 16) __stogir_i32;
typedef __STOGIR_VEC(unsigned int, 16) __stogir_u32;
typedef __STOGIR_VEC(unsigned long long, 16) __stogir_u64;

// Keep operations with a vector expression in the normal optimizer.
// Use GNU assembly for instructions without a corresponding builtin.
#define __STOGIR_BIN(T, name, op) \
    __STOGIR_INTRIN T name(T __a, T __b) { \
        __asm__(op " %1,%0" : "+x"(__a) : "x"(__b)); \
        return __a; \
    }
// Keep pure packed arithmetic in the vector optimizer. A 32-bit
// target still goes through the assembler for these instructions.
#if __has_builtin(__builtin_ia32_paddsw128)
#define __STOGIR_PACKED(name, op, T) \
    __STOGIR_INTRIN __m128i name(__m128i __a, __m128i __b) { \
        return (__m128i)__builtin_ia32_##op##128((T)__a, (T)__b); \
    }
#else
#define __STOGIR_PACKED(name, op, T) __STOGIR_BIN(__m128i, name, #op)
#endif
#define __STOGIR_UNARY(T, name, op, U) \
    __STOGIR_INTRIN T name(U __a) { \
        T __r; \
        __asm__(op " %1,%0" : "=x"(__r) : "x"(__a)); \
        return __r; \
    }
#define __STOGIR_IMM(T, op, a, i) \
    __extension__ ({ T __v = (a); \
        __asm__(op " %1,%0" : "+x"(__v) : "i"((unsigned char)(i))); __v; })
#define __STOGIR_BIN_IMM(T, op, a, b, i) \
    __extension__ ({ T __v = (a), __w = (b); \
        __asm__(op " %2,%1,%0" : "+x"(__v) : "x"(__w), "i"((unsigned char)(i))); __v; })
#endif
