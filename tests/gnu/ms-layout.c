// Adjacent MS bit-fields use whole units, even in packed records.
// An ordinary member ends a run. A zero-width field affects alignment
// only when the preceding field is a nonzero bit-field.
#define off(t, f) __builtin_offsetof(struct t, f)
struct __attribute__((__ms_struct__)) S {
    char a;
    unsigned short b:3;
    unsigned short c:13;
    unsigned int d:1;
    unsigned int e:32;
    char z;
};
struct T {
    char a;
    int :0;
    char b;
    unsigned char c:2;
    unsigned int :0;
    char z;
} __attribute__((ms_struct));
struct __attribute__((packed, ms_struct)) P {
    char a;
    unsigned int b:5;
    unsigned short c:5;
    char z;
};
struct __attribute__((ms_struct)) L { char a; long long b:4; char z; };
struct __attribute__((gcc_struct)) G { unsigned b:2; char z; };
struct D { unsigned b:2; char z; };
#pragma pack(push, 2)
struct __attribute__((ms_struct)) A { char a; unsigned int b:3; char z; };
#pragma pack(pop)
_Static_assert(off(S, z) == 12 && sizeof(struct S) == 16, "units");
_Static_assert(off(T, b) == 1 && off(T, z) == 4 && sizeof(struct T) == 8, "barriers");
_Static_assert(off(P, z) == 7 && sizeof(struct P) == 8, "packed");
_Static_assert(off(L, z) == 16 && sizeof(struct L) == 24, "wide");
_Static_assert(off(A, z) == 6 && sizeof(struct A) == 8, "pack");
_Static_assert(off(G, z) == 1, "override");
#ifdef MS_DEFAULT
_Static_assert(off(D, z) == 4, "ms");
#else
_Static_assert(off(D, z) == 1, "gcc");
#endif
static struct S s = {1, 7, 1901, 1, 0x87654321, 42};

int main(void) {
    volatile struct P p = {1, 27, 12, 42};
    s.c++;
    p.b++;
    if (s.a != 1 || s.b != 7 || s.c != 1902 || s.d != 1 ||
        s.e != 0x87654321 || s.z != 42) return 1;
    return p.a != 1 || p.b != 28 || p.c != 12 || p.z != 42;
}
