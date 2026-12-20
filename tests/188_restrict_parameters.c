/* The promise belongs to the incoming pointer. Hidden results, two-word
   integers, FP aggregates and split records affect its graph position. */
typedef unsigned long Word;
typedef struct { Word a, b; } Pair;
typedef struct { Word a, b, c; } Triple;
typedef struct { double a, b, c, d; } Floats;
#define KEEP __attribute__((noinline))

KEEP int first(int *restrict p, int *q, int n) {
    *p = n;
    *q = 13;
    return *p;
}

KEEP int second(int *p, int q[restrict], int n) {
    *p = n;
    *q = 13;
    return *p;
}

KEEP Triple hidden(__int128 a, Pair b, int *restrict p, int *q, int n) {
    *p = n;
    *q = 13;
    return (Triple){*p, n, 0};
}

KEEP int unrelated(Floats f, __int128 a, int *p, int *restrict q, int *r, int n) {
    *p = n;
    *r = 13;
    return *p;
}

KEEP int qualified(const int *p, int *q, int n) {
    int a = *p;
    *q = n;
    return *p - a;
}

KEEP int escaped(int *restrict p, int *volatile *slot, int n) {
    *slot = p;
    *p = n;
    **slot = 13;
    return *p;
}

KEEP int reads(const int *restrict p, const int *restrict q) {
    return *p + *q + (p == q);
}

KEEP int plain(int *p, int *q, int n) {
    *p = n;
    *q = 13;
    return *p;
}

int main(void) {
    int x = 0, y = 0;
    int *volatile slot;
    if (first(&x, &y, 11) != 11 || x != 11 || y != 13) return 1;
    if (second(&x, &y, 12) != 12 || x != 12 || y != 13) return 2;
    Triple t = hidden(0, (Pair){1, 2}, &x, &y, 14);
    if (t.a != 14 || x != 14 || y != 13) return 3;
    if (unrelated((Floats){0}, 0, &x, &y, &x, 15) != 13) return 4;
    if (qualified(&x, &x, 77) != 64) return 5;
    if (escaped(&x, &slot, 3) != 13 || x != 13 || slot != &x) return 6;
    if (reads(&x, &x) != 27) return 7;
    return plain(&x, &x, 5) != 13;
}
