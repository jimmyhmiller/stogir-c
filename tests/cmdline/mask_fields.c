// Join four byte predicates in every order. The harness supplies the
// definitions in fields.inc, and compiles the scalar driver with Clang.
typedef unsigned long long Word;
typedef unsigned char Byte;

#ifdef DRIVER

#include <stdio.h>
typedef Word (*Predicate)(const Byte *, Byte);
extern Predicate fields[];
Word signed_field(const Byte *, Byte);
Word signed_pair(const Byte *, Byte);
Word overlap(const Byte *, Byte);
Word repeated(const Byte *, Byte);
Word reused(const Byte *, Byte, Word *);
Word crossed_store(Byte *, Byte);
Word greater(const Byte *, Byte);
Word less(const Byte *, Byte);
Word rotated_mask(const Byte *, Byte, unsigned);
Word rotated_byte(const Byte *, unsigned);
Word dirty_word(unsigned, unsigned);
Word walk32(unsigned, const Byte *);
Word walk64(Word, const Byte *);
Word positive_step(Word);
void signed_byte(Word *, int);
void unsigned_half(Word *, unsigned);
void signed_short(Word *, signed char);

#define CHECK(expr, expected) do { \
    Word got = (expr), want = (expected); \
    if (got != want) { \
        fprintf(stderr, "form %d, pattern %u, %s gave %llx, expected %llx\n", form, i, #expr, got, want); \
        return 1; \
    } \
} while (0)

int main(void) {
    Byte bytes[128];
    Word r = 11;
    for (unsigned i = 0; i < 65536; ++i) {
        Byte *p = bytes + (i % 64);
        Byte key = (Byte)(i * 43);
        r = r * 0x99cadb638d323e01ULL + 67;
        Word a = i, b = (i * 251u + 5) & 65535, c = r >> 41 & 65535, d = r >> 12 & 65535;
        if (i % 19 == 0) b = c = d = 0;
        Word mask = a | b << 16 | c << 32 | d << 48;
        Word gt = 0, lt = 0, side = 0, full = 1, low = 1;
        for (unsigned j = 0; j < 64; ++j) {
            p[j] = (mask >> j & 1) ? key : key ^ (Byte)(j * 2 + 1);
            if (mask >> j & 1) {
                full = full * 33 + p[j];
                if (j < 32) low = full;
            }
            gt |= (Word)((signed char)p[j] > (signed char)key) << j;
            lt |= (Word)((signed char)p[j] < (signed char)key) << j;
        }
        int form = 0;
        for (; form < FORMS; ++form) CHECK(fields[form](p, key), mask);
        CHECK(signed_field(p, key), mask | ((a & 32768) ? ~65535ULL : 0));
        CHECK(signed_pair(p, key), mask | ((b & 32768) ? ~0xffffffffULL : 0));
        CHECK(overlap(p, key), a | b << 15 | c << 32 | d << 48);
        CHECK(repeated(p, key), a | a << 16 | c << 32 | d << 48);
        CHECK(reused(p, key, &side), mask);
        CHECK(side, b << 16 | c << 32);
        CHECK(greater(p, key), gt);
        CHECK(less(p, key), lt);
        unsigned k = (unsigned)(r >> 32);
        Word right = (a | a << 16) >> (k & 15) & 65535;
        CHECK(rotated_mask(p, key, k), right);
        CHECK(dirty_word((unsigned)(a | b << 16), k), right);
        CHECK(rotated_byte(p, k), (p[0] * 257u >> (-k & 7)) & 255u);
        CHECK(walk32((unsigned)mask, p), low);
        CHECK(walk64(mask, p), full);
        CHECK(positive_step(mask), mask & (mask + 0xffffffffULL));
        Word lanes[2];
        signed_byte(lanes, (int)r);
        CHECK(lanes[0], (r & 255) * 0x0101010101010101ULL);
        CHECK(lanes[1], lanes[0]);
        unsigned_half(lanes, (unsigned)r);
        CHECK(lanes[0], (r & 65535) * 0x0001000100010001ULL);
        CHECK(lanes[1], lanes[0]);
        signed_short(lanes, (signed char)r);
        CHECK(lanes[0], (Word)(unsigned short)(signed char)r * 0x0001000100010001ULL);
        CHECK(lanes[1], lanes[0]);
        p[18] = key;
        CHECK(crossed_store(p, key), mask & ~(1ULL << 18));
    }
    return 0;
}

#else

#include <emmintrin.h>
#define LOAD(i) _mm_loadu_si128((const __m128i_u *)(p + 16 * (i)))
#define KEY _mm_set1_epi8((char)key)
#define MATCH(i) _mm_movemask_epi8(_mm_cmpeq_epi8(LOAD(i), KEY))
#define B(i) ((Word)MATCH(i) << (16 * (i)))
#define FIELD(name, expr) Word name(const Byte *p, Byte key) { return (expr); }
#include "fields.inc"

// Signed truncations must retain their own sign bit. Overlapping and
// repeated fields cannot be treated as adjacent slices of a larger mask.
FIELD(signed_field, (Word)(short)MATCH(0) | B(1) | B(2) | B(3))
FIELD(signed_pair, (Word)(int)((unsigned)MATCH(1) << 16 | MATCH(0)) | B(2) | B(3))
FIELD(overlap, B(0) | (Word)MATCH(1) << 15 | B(2) | B(3))
FIELD(repeated, B(0) | (Word)MATCH(0) << 16 | B(2) | B(3))

Word reused(const Byte *p, Byte key, Word *side) {
    *side = B(2) | B(1);
    return *side | B(3) | B(0);
}

Word crossed_store(Byte *p, Byte key) {
    Word first = B(0) | B(3);
    p[18] ^= 1;
    return first | B(1) | B(2);
}

// The mask and byte load have zero upper bits. A truncation of an
// arbitrary word may leave upper bits set. Include zero rotate counts.
Word rotated_mask(const Byte *p, Byte key, unsigned k) {
    unsigned short s = MATCH(0);
    return (unsigned short)(s >> (k & 15) | (unsigned)s << (-k & 15));
}
Word rotated_byte(const Byte *p, unsigned k) {
    unsigned char b = p[0];
    return (unsigned char)(b << (k & 7) | b >> (-k & 7));
}
Word dirty_word(unsigned x, unsigned k) {
    unsigned short s = x;
    return (unsigned short)(s >> (k & 15) | (unsigned)s << (-k & 15));
}

// A 32-bit match set can be promoted to 64 bits in the loop.
// The other form really does need all 64 bits.
Word walk32(unsigned x, const Byte *p) {
    Word mask = x, acc = 1;
    while (mask) {
        acc = acc * 33 + p[__builtin_ctzll(mask)];
        mask &= mask - 1;
    }
    return acc;
}
Word walk64(Word mask, const Byte *p) {
    Word acc = 1;
    while (mask) {
        acc = acc * 33 + p[__builtin_ctzll(mask)];
        mask = (mask - 1) & mask;
    }
    return acc;
}
// The same low bits as -1, but a positive constant in a 64-bit add.
Word positive_step(Word x) {
    return (x + 0xffffffffULL) & x;
}

// A sign extension can be skipped only when the source covers the
// whole element. For signed_short it supplies the top eight bits.
void signed_byte(Word *out, int x) {
    _mm_storeu_si128((__m128i_u *)out, _mm_set1_epi8((char)x));
}
void unsigned_half(Word *out, unsigned x) {
    _mm_storeu_si128((__m128i_u *)out, _mm_set1_epi16((short)x));
}
void signed_short(Word *out, signed char x) {
    _mm_storeu_si128((__m128i_u *)out, _mm_set1_epi16((short)x));
}

// Only equality commutes when folding the memory operand.
#define GT(i) ((Word)_mm_movemask_epi8(_mm_cmpgt_epi8(LOAD(i), KEY)) << (16 * (i)))
#define LT(i) ((Word)_mm_movemask_epi8(_mm_cmpgt_epi8(KEY, LOAD(i))) << (16 * (i)))
FIELD(greater, GT(3) | GT(2) | GT(1) | GT(0))
FIELD(less, LT(3) | LT(2) | LT(1) | LT(0))

#endif
