/* Records with members that count for nothing where they are passed, and with halves that are only
   kept (__fp16). Compile the two parts with different compilers. On AArch64 Linux that is gcc: clang there
   passes `no_floats_inside`, unions with a bit-field of no width and records of nothing but bits without a
   name otherwise, and we do as gcc. */
#include <stdio.h>
#include <string.h>

typedef struct {} none;
typedef float pair __attribute__((vector_size(8)));
typedef struct { none e; float a; } first1;
typedef struct { none e; double a, b; } first2;
typedef struct { none e; _Float16 a, b, c; } first3;
typedef struct { none e; pair a; } first4;
typedef struct { none e; _Complex float a; } first5;
typedef struct { float a; none e; float b; } amid;
typedef struct { float a, b, c, d; none e; } last;
typedef struct { none e[3]; float a; } array;
typedef struct { none e[0]; float a; } no_array;
typedef struct { float z[0]; float a; } no_floats;
typedef struct { struct { float z[0]; } e; float a; } no_floats_inside;
typedef struct { int : 0; float a; } no_bits;
typedef struct { float a; int : 0; float b; } no_bits_amid;
typedef struct { struct { int : 0; } e; double a, b; } no_bits_inside;
typedef struct { struct { none e; } e; struct { none e; float a; } b[2]; } nested;
typedef struct { union {} e; float a, b, c, d; } empty_union;
typedef struct { union { int : 0; } e; double a; } union_of_no_bits;
typedef struct { none e; float a, b, c, d, f; } five;
typedef union { none e; float a[3]; } one_of;
typedef struct { none e; long a; float b[2]; } mixed;
typedef struct { __fp16 a; } kept1;
typedef struct { __fp16 a[2]; } kept2;
typedef struct { __fp16 a[4], b[4]; } kept8;
typedef struct { float f; __fp16 a[2]; } kept_float;
typedef struct { __fp16 a[4]; long b; } kept_long;
typedef struct { long b; struct { __fp16 a[4]; } c; } kept_inside;
typedef union { __fp16 a; short b; } kept_or_short;
/* On x86-64 gcc has bits without a name go in an integer register, as we do, also those of no width in a
   union, and clang has them count for nothing: only elsewhere is there one answer. */
#ifndef __x86_64__
typedef struct { int : 3; } unnamed;
typedef struct { unnamed e; float a; } after_unnamed;
typedef union { double a; unsigned char : 0; } no_bits_beside;
typedef struct { union { double a; int : 0; } b; } no_bits_beside_inside;
#define EACH_UNNAMED(X) X(after_unnamed) X(no_bits_beside) X(no_bits_beside_inside)
#else
#define EACH_UNNAMED(X)
#endif

#define EACH(X) X(first1) X(first2) X(first3) X(first4) X(first5) X(amid) X(last) X(array) X(no_array) \
    X(no_floats) X(no_floats_inside) X(no_bits) X(no_bits_amid) X(no_bits_inside) X(nested) X(empty_union) \
    X(union_of_no_bits) \
    X(five) X(one_of) X(mixed) X(kept1) X(kept2) X(kept8) X(kept_float) X(kept_long) X(kept_inside) X(kept_or_short) EACH_UNNAMED(X)

extern int bad;
static void fill(void *at, int n, int from)
{
    for (int i = 0; i < n; i++) ((unsigned char *)at)[i] = (unsigned char)(from + i * 7);
}
static void check(const void *at, int n, int from, const char *name, const char *what)
{
    for (int i = 0; i < n; i++)
        if (((const unsigned char *)at)[i] != (unsigned char)(from + i * 7)) {
            printf("%s: %s is not what was passed\n", name, what);
            bad = 1;
            return;
        }
}

#define DECLARE(T) T through_##T(long p, T x, float f, T y, int n, T z, long q);
EACH(DECLARE)

/* Bits without a name are nobody's: what is passed beside a record of them has to be right. */
#ifndef __x86_64__
long beside(unnamed a, long p, unnamed b, long q);
unnamed gives(unnamed a, long p, long *out);
#endif

#ifdef CALLEE
#ifndef __x86_64__
long beside(unnamed a, long p, unnamed b, long q) { return p * 100 + q; }
unnamed gives(unnamed a, long p, long *out) { *out = p; return a; }
#endif
#define DEFINE(T) T through_##T(long p, T x, float f, T y, int n, T z, long q)                      \
{                                                                                                  \
    check(&x, sizeof x, 1, #T, "the first");                                                       \
    check(&y, sizeof y, 60, #T, "the second");                                                     \
    check(&z, sizeof z, 120, #T, "the third");                                                     \
    if (p != 11 || f != 2.5f || n != 13 || q != 17) { printf("%s: what is between\n", #T); bad = 1; } \
    return y;                                                                                      \
}
EACH(DEFINE)
#else
int bad;
int main(void)
{
#define CALL(T) {                                                                                  \
        T x, y, z, r;                                                                              \
        fill(&x, sizeof x, 1); fill(&y, sizeof y, 60); fill(&z, sizeof z, 120);                    \
        r = through_##T(11, x, 2.5f, y, 13, z, 17);                                                \
        check(&r, sizeof r, 60, #T, "what is returned");                                           \
    }
    EACH(CALL)
#ifndef __x86_64__
    unnamed u;
    long out = 0;
    memset(&u, 0, sizeof u);
    if (beside(u, 5, u, 7) != 507) { printf("beside bits without a name\n"); bad = 1; }
    gives(u, 9, &out);
    if (out != 9) { printf("after bits without a name\n"); bad = 1; }
#endif
    return bad;
}
#endif
