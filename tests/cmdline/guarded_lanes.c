// Compile the kernels with Stogir and the scalar checks with the system
// compiler. Inactive suffixes can extend into the inaccessible page.
typedef unsigned long N;
typedef unsigned char B;
typedef unsigned short H;
typedef unsigned W;
typedef unsigned long D;

#ifndef DRIVER
#define FIND(T) \
N first_##T(const T *a, N n, T value) { \
    for (N i = 0; i < n; ++i) if (a[i] == value) return i; \
    return n; \
} \
N first_other_##T(const T *a, N n, T value) { \
    for (N i = 0; i < n; ++i) if (a[i] != value) return i; \
    return n; \
} \
N last_##T(const T *a, N n, T value) { \
    N at = n; \
    for (N i = 0; i < n; ++i) if (a[i] == value) at = i; \
    return at; \
} \
N other_##T(const T *a, N n, T value) { \
    N at = n; \
    for (N i = 0; i < n; ++i) if (a[i] != value) at = i; \
    return at; \
}

#define KERNELS(T) \
void range_##T(T *restrict d, const T *a, const T *b, N n) { \
    for (N i = 0; i < n; ++i) d[i] = a[i] >= 7 && a[i] <= 80 ? b[i] : 0; \
} \
void merge_##T(T *restrict d, const T *a, const T *b, N n) { \
    for (N i = 0; i < n; ++i) d[i] = a[i] < 81 ? b[i] : 13; \
} \
void shared_##T(T *restrict d, T *restrict z, const T *a, const T *b, N n) { \
    for (N i = 0; i < n; ++i) if (a[i] < 81) { \
        T x = a[i] + b[i]; \
        d[i] = x; \
        z[i] = 2 * x; \
    } \
} \
void fill_##T(T *restrict d, const T *a, N n, T value) { \
    for (N i = 0; i < n; ++i) if (a[i] < 81) d[i] = value; \
} \
void copy_##T(T *restrict d, const T *a, const T *b, N n) { \
    for (N i = 0; i < n; ++i) if (a[i] < 81) d[i] = b[i]; \
} \
N filter_##T(T *d, const T *a, const T *b, N n, N cursor) { \
    for (N i = 0; i < n; ++i) if (b[i] < a[i]) d[cursor++] = a[i]; \
    return cursor; \
} \
void skip_##T(T *restrict d, const T *a, const T *b, N n) { \
    for (N i = 1; i < n; ++i) if (a[i] < 81) d[i] = d[i-1] + b[i]; \
} \
void alternating_##T(T *restrict d, const T *a, const T *b, N n) { \
    for (N i = 0; i < n; ++i) if (a[i] < b[i]) d[2*i] = b[i]; \
}

#else
#include <sys/mman.h>
#include <unistd.h>
#include <stdio.h>
#include <math.h>

#define FIND(T) \
N first_##T(const T *, N, T); \
N first_other_##T(const T *, N, T); \
N last_##T(const T *, N, T); \
N other_##T(const T *, N, T);

#define KERNELS(T) \
void range_##T(T *, const T *, const T *, N); \
void merge_##T(T *, const T *, const T *, N); \
void shared_##T(T *, T *, const T *, const T *, N); \
void fill_##T(T *, const T *, N, T); \
void copy_##T(T *, const T *, const T *, N); \
N filter_##T(T *, const T *, const T *, N, N); \
void skip_##T(T *, const T *, const T *, N); \
void alternating_##T(T *, const T *, const T *, N); \
static int test_##T(T *end, T *dest, N n, N valid, unsigned mask) { \
    T a[521], out[521], *b = end - valid, *d = dest - valid; \
    N last = n, other = n; \
    for (N i = 0; i < n; ++i) { \
        int take = i < valid && (mask & (1u << (i & 15))); \
        a[i] = take ? (i & 1 ? 7 : 80) : 81; \
        if (take) other = i; else last = i; \
        if (i < valid) { b[i] = (T)(19 * i + 53); d[i] = 112; } \
    } \
    if (last_##T(a, n, 81) != last || other_##T(a, n, 81) != other) return 1; \
    range_##T(out, a, b, n); \
    for (N i = 0; i < n; ++i) if (out[i] != (a[i] == 81 ? 0 : b[i])) return 2; \
    merge_##T(out, a, b, n); \
    for (N i = 0; i < n; ++i) if (out[i] != (a[i] == 81 ? 13 : b[i])) return 3; \
    for (N i = 0; i < n; ++i) out[i] = 19; \
    shared_##T(d, out, a, b, n); \
    for (N i = 0; i < n; ++i) { \
        T x = a[i] < 81 ? (T)(a[i] + b[i]) : 112; \
        if (i < valid && d[i] != x) return 11; \
        if (out[i] != (a[i] < 81 ? (T)(2*x) : 19)) return 12; \
    } \
    fill_##T(d, a, n, 239); \
    for (N i = 0; i < valid; ++i) if (d[i] != (a[i] == 81 ? 112 : 239)) return 4; \
    copy_##T(d, a, b, n); \
    for (N i = 0; i < valid; ++i) if (d[i] != (a[i] == 81 ? 112 : b[i])) return 5; \
    for (N i = 0; i < valid; ++i) d[i] = out[i] = (T)(151 + 23*i); \
    skip_##T(d, a, b, n); \
    for (N i = 1; i < valid; ++i) if (a[i] < 81) out[i] = out[i-1] + b[i]; \
    for (N i = 0; i < valid; ++i) if (d[i] != out[i]) return 6; \
    N span = valid ? 2 * valid - 1 : 0; \
    d = dest - span; \
    for (N i = 0; i < span; ++i) d[i] = 13; \
    for (N i = 0; i < n; ++i) out[i] = a[i] < 81 ? 81 : 7; \
    alternating_##T(d, a, out, n); \
    for (N i = 0; i < span; ++i) { \
        T want = !(i & 1) && a[i/2] < out[i/2] ? out[i/2] : 13; \
        if (d[i] != want) return 7; \
    } \
    /* A filter may receive a destination exactly as long as the \
       selected output, including zero. Check the untouched prefix \
       and both orders of a transition between short and full groups. */ \
    N start = 3, count = start; \
    b = end - n; \
    for (N i = 0; i < n; ++i) { \
        a[i] = (T)(1 + (37*i + i/29) % 253); \
        b[i] = mask & (1u << (i & 15)) ? 0 : a[i]; \
        if (b[i] < a[i]) out[count++ - start] = a[i]; \
    } \
    d = dest - count; \
    for (N i = 0; i < count; ++i) d[i] = 255; \
    if (filter_##T(d, a, b, n, start) != count) return 8; \
    for (N i = 0; i < count; ++i) if (d[i] != (i < start ? 255 : out[i-start])) return 9; \
    if (filter_##T(a, a, b, n, 0) != count - start) return 10; \
    for (N i = 0; i < count - start; ++i) if (a[i] != out[i]) return 11; \
    return 0; \
}
#endif

FIND(B)
FIND(H)
FIND(W)
FIND(D)
FIND(float)
FIND(double)

KERNELS(B)
KERNELS(H)
KERNELS(W)
KERNELS(D)

// Read selected records by field and put each field in its own column.
typedef struct { float x, y, z, w; } Point;
typedef struct { float x, y; } Pair;
typedef struct { double x, y; } Doubles;
typedef struct { D x, y; } Longs;
typedef struct { W x, y, z, w; } Words;
#ifndef DRIVER
#define FOUR(field, off) do { \
    d[off]   = a.field + t[0]; d[off+1] = b.field + t[1]; \
    d[off+2] = c.field + t[2]; d[off+3] = e.field + t[3]; \
} while (0)
void gather_points(float *restrict d, const float *t, const int *index,
                   const Point *p, const Point *fallback) {
    Point base = *fallback;
    Point a = index[0] ? p[index[0]-1] : base;
    Point b = index[1] ? p[index[1]-1] : base;
    Point c = index[2] ? p[index[2]-1] : base;
    Point e = index[3] ? p[index[3]-1] : base;
    FOUR(x,0); FOUR(y,4); FOUR(z,8); FOUR(w,12);
    d[16] = b.z;
}
void gather_pairs(float *restrict d, const float *t, const int *index, const Pair *p) {
    Pair base = { 4.5f, -7.25f };
    Pair a = index[0] ? p[index[0]-1] : base;
    Pair b = index[1] ? p[index[1]-1] : base;
    Pair c = index[2] ? p[index[2]-1] : base;
    Pair e = index[3] ? p[index[3]-1] : base;
    FOUR(x,0); FOUR(y,4);
}
#define CHOOSE(dst, i) do { \
    if (index[i]) { \
        const Pair *s = p + index[i] - 1; \
        dst.x = s->x; \
        *where = 400 + i; \
        dst.y = s->y; \
    } else dst = (Pair){ 4.5f, -7.25f }; \
} while (0)
void gather_updates(float *restrict d, const float *t, const int *index,
                    const Pair *p, float *where) {
    Pair a, b, c, e;
    CHOOSE(a,0); CHOOSE(b,1); CHOOSE(c,2); CHOOSE(e,3);
    FOUR(x,0); FOUR(y,4);
}
#undef CHOOSE
void gather_doubles(double *restrict d, const double *t, const int *index, const Doubles *p) {
    Doubles a = index[0] ? p[index[0]-1] : (Doubles){ -3.5, 7.125 };
    Doubles b = index[1] ? p[index[1]-1] : (Doubles){ -3.5, 7.125 };
    d[0] = a.x + t[0]; d[1] = b.x + t[1];
    d[2] = a.y + t[0]; d[3] = b.y + t[1];
    d[4] = a.y;
}
void gather_longs(D *restrict d, const D *t, const int *index, const Longs *p, const Longs *f) {
    Longs base = *f;
    Longs a = index[0] ? p[index[0]-1] : base;
    Longs b = index[1] ? p[index[1]-1] : base;
    d[0] = a.x + t[0]; d[1] = b.x + t[1];
    d[2] = a.y + t[0]; d[3] = b.y + t[1];
}
void gather_words(W *restrict d, const W *t, const int *index, const Words *p, const Words *f) {
    Words base = *f;
    Words a = index[0] ? p[index[0]-1] : base;
    Words b = index[1] ? p[index[1]-1] : base;
    Words c = index[2] ? p[index[2]-1] : base;
    Words e = index[3] ? p[index[3]-1] : base;
    FOUR(x,0); FOUR(y,4); FOUR(z,8); FOUR(w,12);
    d[16] = b.w;
}
#undef FOUR
#else
void gather_points(float *, const float *, const int *, const Point *, const Point *);
void gather_pairs(float *, const float *, const int *, const Pair *);
void gather_updates(float *, const float *, const int *, const Pair *, float *);

void gather_doubles(double *, const double *, const int *, const Doubles *);
void gather_longs(D *, const D *, const int *, const Longs *, const Longs *);
void gather_words(W *, const W *, const int *, const Words *, const Words *);

// Try the input against either guard. The zero index selects the
// default and the ordinary address before the array must not be read.
static int check_gathers(B *first, B *end, float *out) {
    Point fallback = {13.5f, -62.5f, -4.5f, 33.25f};
    float t[4] = {1.5f, -3.25f, 0.25f, 8.0f};
    int k[4];
    for (int at_end = 0; at_end < 2; ++at_end) {
        for (unsigned mask = 0; mask != 16; ++mask) {
            Point *a = at_end ? (Point *)end - 4 : (Point *)first;
            for (int j = 0; j < 4; ++j) {
                a[j] = (Point){j+1.0f, j+7.25f, j+25.5f, j-17.5f};
                k[j] = mask & (1u << j) ? 4-j : 0;
            }
            float *d = out-17;
            gather_points(d,t,k,a,&fallback);
            for (int j = 0; j < 4; ++j) {
                Point x = k[j] ? a[k[j]-1] : fallback;
                if (d[j] != x.x+t[j] || d[j+4] != x.y+t[j] ||
                    d[j+8] != x.z+t[j] || d[j+12] != x.w+t[j] ||
                    (j == 1 && d[16] != x.z)) return 1;
            }
            Doubles *b = at_end ? (Doubles *)end - 4 : (Doubles *)first;
            double dt[2] = {0.75, -2.25}, *dd = (double *)out - 5;
            for (int j = 0; j < 4; ++j) b[j] = (Doubles){j-0.5, j+63.25};
            gather_doubles(dd,dt,k,b);
            for (int j = 0; j < 2; ++j) {
                Doubles x = k[j] ? b[k[j]-1] : (Doubles){-3.5, 7.125};
                if (dd[j] != x.x+dt[j] || dd[j+2] != x.y+dt[j] ||
                    (j == 0 && dd[4] != x.y)) return 4;
            }
            Longs *l = at_end ? (Longs *)end - 4 : (Longs *)first;
            Longs lf = {0x8123456789abcdefUL, ~0UL};
            D lt[2] = {~8UL, 33}, *ld = (D *)out - 4;
            for (int j = 0; j < 4; ++j) l[j] = (Longs){~(D)j, 0x800000000UL+j};
            gather_longs(ld,lt,k,l,&lf);
            for (int j = 0; j < 2; ++j) {
                Longs x = k[j] ? l[k[j]-1] : lf;
                if (ld[j] != x.x+lt[j] || ld[j+2] != x.y+lt[j]) return 5;
            }
            Words *w = at_end ? (Words *)end - 4 : (Words *)first;
            Words wf = {0x80706050, ~0u, 0xe54c0034, 6};
            W wt[4] = {~0u, 0, 75, 16}, *wd = (W *)out - 17;
            for (int j = 0; j < 4; ++j) w[j] = (Words){7+j, 0x84444444u+j, ~j, 12-j};
            gather_words(wd,wt,k,w,&wf);
            for (int j = 0; j < 4; ++j) {
                Words x = k[j] ? w[k[j]-1] : wf;
                if (wd[j] != x.x+wt[j] || wd[j+4] != x.y+wt[j] ||
                    wd[j+8] != x.z+wt[j] || wd[j+12] != x.w+wt[j] ||
                    (j == 1 && wd[16] != x.w)) return 6;
            }
            Pair *p = at_end ? (Pair *)end - 4 : (Pair *)first;
            d = out-8;
            // The intervening store can alias either field of any row.
            for (int alias = -1; alias < 8; ++alias) {
                Pair ref[4];
                for (int j = 0; j < 4; ++j) ref[j] = p[j] = (Pair){ j+5.75f, j-2.0f };
                if (alias < 0) gather_pairs(d,t,k,p);
                else gather_updates(d,t,k,p,alias & 1 ? &p[alias/2].y : &p[alias/2].x);
                for (int j = 0; j < 4; ++j) {
                    float x = k[j] ? ref[k[j]-1].x : 4.5f;
                    if (alias >= 0 && k[j]) {
                        if (alias & 1) ref[alias/2].y = 400+j;
                        else ref[alias/2].x = 400+j;
                    }
                    float y = k[j] ? ref[k[j]-1].y : -7.25f;
                    if (d[j] != x+t[j] || d[j+4] != y+t[j]) return 2;
                }
                for (int j = 0; j < 4; ++j)
                    if (p[j].x != ref[j].x || p[j].y != ref[j].y) return 3;
            }
        }
    }
    return 0;
}
#endif

// Put the last field of the final row against the guard. Reassociation
// would lose the small values between the two cancelling terms.
#ifndef DRIVER
#define ROWS(T) \
void rows_##T(T *restrict d, const T *restrict a, N n) { \
    for (N i = 0; i < n; ++i) { \
        T s = 0; \
        for (N j = 0; j < 7; ++j) s += a[7 * i + j]; \
        d[i] = s; \
    } \
}
#else
#define ROWS(T) \
void rows_##T(T *, const T *, N); \
static int rows_test_##T(T *end, T *dest, N n, T big, T neg) { \
    T *a = end - 7 * n, *d = dest - n; \
    for (N i = 0; i < 7 * n; ++i) \
        a[i] = i % 7 == 2 ? big : i % 7 == 4 ? neg : (T)(i * 11 + 7); \
    rows_##T(d, a, n); \
    for (N i = 0; i < n; ++i) { \
        T s = 0; \
        for (N j = 0; j < 7; ++j) s += a[7 * i + j]; \
        if (s != d[i]) return 1; \
    } \
    return 0; \
}
#endif
ROWS(B)
ROWS(H)
ROWS(W)
ROWS(D)
ROWS(float)
ROWS(double)

// Each vector holds several rows. Use a distinct wrapped sum in
// every lane, including the last full vector before the page ends.
#ifndef DRIVER
void sum_four(W *restrict d, const W *restrict a, N n) {
    for (N i = 0; i < n; ++i)
        d[i] = a[4*i] + a[4*i+1] + a[4*i+2] + a[4*i+3];
}
#else
void sum_four(W *, const W *, N);
static int check_sum_four(W *end, W *dest, N n) {
    W *a = end - 4*n, *d = dest - n;
    for (N i = 0; i < 4*n; ++i) a[i] = (i*i + 23*i + 79) * 0x9e3779b9u;
    sum_four(d, a, n);
    for (N i = 0; i < n; ++i) {
        W s = 0;
        for (N j = 0; j < 4; ++j) s += a[4*i+j];
        if (s != d[i]) return 1;
    }
    return 0;
}
#endif

// Record boundaries move relative to the lanes on every transfer.
// The two-column sum may end one lane before the end of a triple.
#ifndef DRIVER
#define RECORDS(T) \
void flip_##T(T *restrict d, const T *restrict a, N n) { \
    for (N i = 0; i < n; ++i) { \
        d[3*i] = a[3*i+2]; d[3*i+1] = a[3*i+1]; d[3*i+2] = a[3*i]; \
    } \
} \
void triple_##T(T *restrict d, const T *restrict a, N n) { \
    for (N i = 0; i < n; ++i) d[3*i] = d[3*i+1] = d[3*i+2] = a[i]; \
} \
void first_two_##T(T *restrict d, const T *restrict a, N n) { \
    for (N i = 0; i < n; ++i) d[i] = a[3*i] + a[3*i+1]; \
} \
void mixed_##T(T *d, const T *a, const T *b, N n) { \
    for (N i = 0; i < n; ++i) { \
        d[3*i] = a[3*i] + b[3*i+2]; \
        d[3*i+1] = a[3*i+1]; \
        d[3*i+2] = b[3*i]; \
    } \
} \
void rotated_##T(T *restrict d, const T *a, const T *b, N n) { \
    for (N i = 0; i < n; ++i) { \
        d[3*i] = b[3*i+1]; \
        d[3*i+1] = a[3*i+2] - b[3*i]; \
        d[3*i+2] = a[3*i+1] + a[3*i]; \
    } \
} \
void slide_four_##T(T *restrict d, N n) { \
    for (N i = 0; i < n; ++i) { \
        T a = d[4*i], b = d[4*i+1], c = d[4*i+2]; \
        d[4*i+1] = a; d[4*i+2] = b; d[4*i+3] = c; \
    } \
} \
void every_other_##T(T *restrict d, const T *a, const T *b, N n) { \
    for (N i = 0; i < n; ++i) d[2*i] = a[2*i] + b[2*i]; \
} \
void pack_four_##T(T *restrict d, const T *restrict a, N n) { \
    for (N i = 0; i < n; ++i) { \
        d[4*i] = a[i]; d[4*i+1] = a[n+i]; d[4*i+2] = a[2*n+i]; d[4*i+3] = a[3*n+i]; \
    } \
}
#else
#define RECORDS(T) \
void flip_##T(T *, const T *, N); \
void triple_##T(T *, const T *, N); \
void first_two_##T(T *, const T *, N); \
void mixed_##T(T *, const T *, const T *, N); \
void rotated_##T(T *, const T *, const T *, N); \
void slide_four_##T(T *, N); \
void every_other_##T(T *, const T *, const T *, N); \
void pack_four_##T(T *, const T *, N); \
static int records_test_##T(T *end, T *dest, N n) { \
    T *a = end - 4*n, *d = dest - 4*n; \
    for (N i = 0; i < 4*n; ++i) a[i] = (T)(37*i + i/17 + 11); \
    /* The 0,0,1,2 order puts a masked source in the upper SIMD bank. */ \
    for (N i = 0; i < 4*n; ++i) d[i] = a[i]; \
    slide_four_##T(d, n); \
    for (N i = 0; i < 4*n; ++i) if (d[i] != a[i - (i%4 != 0)]) return 7; \
    /* Both the input and output stop immediately after the last even lane. */ \
    N len = n ? 2*n-1 : 0; \
    T *left = end - len, *right = dest - 2*len, *output = dest - len; \
    for (N i = 0; i < len; ++i) { right[i] = (T)(i + 13); output[i] = (T)17; } \
    every_other_##T(output, left, right, n); \
    for (N i = 0; i < len; ++i) if (output[i] != (i % 2 ? (T)17 : (T)(left[i] + right[i]))) return 8; \
    pack_four_##T(d, a, n); \
    for (N i = 0; i < 4*n; ++i) if (d[i] != a[(i%4)*n + i/4]) return 1; \
    a = end - 3*n; d = dest - 3*n; \
    flip_##T(d, a, n); \
    for (N i = 0; i < 3*n; ++i) if (d[i] != a[3*(i/3) + 2 - i%3]) return 2; \
    T *b = d - 3*n; \
    for (N i = 0; i < 3*n; ++i) b[i] = (T)(29*i + 173); \
    rotated_##T(d, a, b, n); \
    for (N i = 0; i < 3*n; i += 3) { \
        if (d[i] != b[i+1] || d[i+1] != (T)(a[i+2] - b[i]) || d[i+2] != (T)(a[i+1] + a[i])) return 5; \
    } \
    /* No padding for the unused last field. */ \
    a = end - (n ? 3*n-1 : 0); \
    mixed_##T(d, a, b, n); \
    for (N i = 0; i < 3*n; i += 3) { \
        if (d[i] != (T)(a[i] + b[i+2]) || d[i+1] != a[i+1] || d[i+2] != b[i]) return 6; \
    } \
    a = end - n; \
    triple_##T(d, a, n); \
    for (N i = 0; i < 3*n; ++i) if (d[i] != a[i/3]) return 3; \
    a = end - (n ? 3*n-1 : 0); d = dest - n; \
    first_two_##T(d, a, n); \
    for (N i = 0; i < n; ++i) if (d[i] != (T)(a[3*i] + a[3*i+1])) return 4; \
    return 0; \
}
#endif
RECORDS(B)
RECORDS(H)
RECORDS(W)
RECORDS(D)
RECORDS(float)
RECORDS(double)

// Force the halfword gathers through both halves of a wide register,
// then scatter only the occupied column of a partial final record.
#ifndef DRIVER
void update_four(H *restrict d, const H *a, const H *b, N n) {
    for (N i = 0; i < n; ++i) d[4*i] += a[i] + b[4*i];
}
#else
void update_four(H *, const H *, const H *, N);
static int four_end(H *end, H *dest, N n) {
    N span = n ? 4*n-3 : 0;
    H *b = end - span, *d = dest - span, *a = b - n;
    for (N i = 0; i < n; ++i) a[i] = 63733*i + 175;
    for (N i = 0; i < span; ++i) {
        b[i] = 31931*i + 32719;
        d[i] = i + 17;
    }
    update_four(d, a, b, n);
    for (N i = 0; i < span; ++i) {
        H expected = i + 17;
        if (!(i & 3)) expected += a[i/4] + b[i];
        if (d[i] != expected) return 1;
    }
    return 0;
}
#endif

// Each store can have up to three inaccessible lanes after it.
#ifndef DRIVER
#define GAPS(T, K) \
void gaps_##T##K(T *restrict d, const T *a, const T *b, N n) { \
    for (N i = 0; i < n; ++i) d[K * i] = a[i] + b[i]; \
}
#else
#define GAPS(T, K) \
void gaps_##T##K(T *, const T *, const T *, N); \
static int gaps_test_##T##K(T *dest, N n) { \
    N length = n ? K * (n - 1) + 1 : 0; \
    T *d = dest - length; \
    T a[145], b[145]; \
    for (N i = 0; i < n; ++i) { a[i] = (T)(17 * i); b[i] = (T)(21 - 3 * i); } \
    for (N i = 0; i < length; ++i) d[i] = 99; \
    gaps_##T##K(d, a, b, n); \
    for (N i = 0; i < length; ++i) if (d[i] != (i % K ? 99 : (T)(a[i / K] + b[i / K]))) return 1; \
    return 0; \
}
#endif
#define ALL_GAPS(T) GAPS(T, 2) GAPS(T, 3) GAPS(T, 4)
ALL_GAPS(B)
ALL_GAPS(H)
ALL_GAPS(W)
ALL_GAPS(D)

// The last record has only one readable input. Its other fields can
// contain anything, including a float whose addition would overflow.
#ifndef DRIVER
#define UPDATE(T) \
void add_pairs_##T(T *restrict d, const T *restrict a, const T *restrict b, N n) { \
    for (N i = 0; i < n; ++i) d[2*i] += a[i] + b[2*i]; \
} \
void update_##T(T *restrict d, const T *restrict a, N n) { \
    for (N i = 0; i < n; ++i) d[3*i+2] = d[3*i] + a[3*i]; \
}
#else
#include <float.h>
#include <fenv.h>
#define UPDATE(T) \
void add_pairs_##T(T *, const T *, const T *, N); \
void update_##T(T *, const T *, N); \
static int update_test_##T(T *input, T *output, N n, T gap, int strict) { \
    N span = n ? 2*n - 1 : 0; \
    T *pairs = output - span, *dense = input - n, *sparse = dense - span; \
    for (N i = 0; i < n; ++i) dense[i] = (T)(i + 31); \
    for (N i = 0; i < span; ++i) { \
        sparse[i] = (i & 1) ? gap : (T)(i + 97); \
        pairs[i] = (i & 1) ? gap : (T)(19*i); \
    } \
    if (strict) feclearexcept(FE_ALL_EXCEPT); \
    add_pairs_##T(pairs, dense, sparse, n); \
    if (strict && fetestexcept(FE_INVALID | FE_OVERFLOW)) return 1; \
    for (N i = 0; i < span; ++i) { \
        T expected = (i & 1) ? gap : (T)((T)(19*i) + (dense[i/2] + sparse[i])); \
        if (pairs[i] != expected) return 1; \
    } \
    N len = n ? 3*n - 2 : 0; \
    T *a = input - len, *d = output - 3*n; \
    for (N i = 0; i < len; ++i) a[i] = i % 3 ? gap : (T)(i + 17); \
    for (N i = 0; i < 3*n; ++i) d[i] = i % 3 ? gap : (T)(11*i); \
    if (strict) feclearexcept(FE_ALL_EXCEPT); \
    update_##T(d, a, n); \
    if (strict && fetestexcept(FE_INVALID | FE_OVERFLOW)) return 1; \
    for (N i = 0; i < 3*n; i += 3) { \
        T original = (T)(11*i); \
        if (d[i] != original || d[i+1] != gap || d[i+2] != (T)(original + a[i])) return 1; \
    } \
    return 0; \
}
#endif
UPDATE(B)
UPDATE(H)
UPDATE(W)
UPDATE(D)
UPDATE(float)
UPDATE(double)

// The read in each round must observe the previous store. The last
// destination is immediately followed by an inaccessible page.
#ifndef DRIVER
#define ORDERED(T) \
void ordered_##T(volatile T *d, const volatile T *a, N n) { \
    for (N i = 0; i < n; ++i) d[i] = a[i]; \
}
#else
#define ORDERED(T) \
void ordered_##T(volatile T *, const volatile T *, N); \
static int ordered_test_##T(T *end, N n) { \
    T *a = end - n - 1; \
    for (N i = 0; i <= n; ++i) a[i] = (T)(i+1); \
    ordered_##T(a+1, a, n); \
    for (N i = 0; i <= n; ++i) if (a[i] != 1) return 1; \
    return 0; \
}
#endif
ORDERED(B)
ORDERED(H)
ORDERED(W)
ORDERED(D)
ORDERED(float)
ORDERED(double)

// Two full eight-lane groups and every partial ending. A run can
// start or stop at either boundary, including after an idle group.
#ifndef DRIVER
void reset_scan(D *restrict d, const D *a, const D *b, N n) {
    for (N i = 1; i < n; ++i) d[i] = b[i] > 2 ? d[i - 1] + a[i] : a[i];
}
void skip_scan(D *restrict d, const D *a, const D *b, N n) {
    for (N i = 1; i < n; ++i) if (b[i] > 2) d[i] = d[i - 1] + a[i];
}
#else
void reset_scan(D *, const D *, const D *, N);
void skip_scan(D *, const D *, const D *, N);
static int scan_test(D *end, D *limit) {
    D a[25], expected[25];
    for (N mask = 0; mask < 65536; ++mask) {
        N n = 18 + mask % 8;
        D *b = end - n, *d = limit - n;
        for (N i = 1; i < n; ++i) {
            a[i] = (i & 1 ? ~mask : mask) + i * 31;
            b[i] = (mask & (1ul << ((i - 1) & 15))) ? ~i : 2;
        }
        for (int skip = 0; skip <= 1; ++skip) {
            for (N i = 0; i < n; ++i) {
                d[i] = 73 * i + 87;
                expected[i] = i == 0 ? d[i] : b[i] > 2 ? expected[i - 1] + a[i] : skip ? d[i] : a[i];
            }
            if (skip) skip_scan(d, a, b, n);
            else reset_scan(d, a, b, n);
            for (N i = 0; i < n; ++i) if (d[i] != expected[i]) {
                fprintf(stderr, "scan skip=%d mask=%lx n=%lu i=%lu\n", skip, mask, n, i);
                return 1;
            }
        }
    }
    return 0;
}
#endif

// The destination starts immediately after a guard page. The first
// flag and the entire suffix after valid are off. A skipped group
// must not preserve the previous group's carry as a known value.
#ifndef DRIVER
#define PREFIX(T) \
void prefix_##T(T *restrict d, const T *a, const T *b, N n) { \
    for (long i = 0; i < (long)n; ++i) if (a[i] != 0) d[i] = d[i-1] + b[i]; \
}
#else
#define PREFIX(T) \
void prefix_##T(T *, const T *, const T *, N); \
static int prefix_test_##T(T *end, T *d, T *limit) { \
    T expected[57]; \
    for (N m = 0; m < 256; ++m) { \
        N n = 49 + m % 9; \
        T *a = end - n; \
        for (N valid = 0; valid <= n; valid += 1) { \
            T *b = limit - valid; \
            for (N i = 0; i < n; ++i) { \
                int take = i && i < valid && (i < 16 || i >= 24) && (m & (1u << (i & 7))); \
                a[i] = take ? (i & 1 ? __builtin_nan("") : -2) : -0.0; \
                d[i] = expected[i] = (T)(2 * i + 7); \
                if (take) { \
                    b[i] = (T)(i % 4 == 0 ? 1e30 : i % 4 == 2 ? -1e30 : i); \
                    expected[i] = expected[i-1] + b[i]; \
                } \
            } \
            prefix_##T(d, a, b, n); \
            for (N i = 0; i < n; ++i) if (d[i] != expected[i]) { \
                fprintf(stderr, "prefix_%s mask=%lx valid=%lu n=%lu i=%lu\n", #T, m, valid, n, i); \
                return 1; \
            } \
        } \
    } \
    return 0; \
}
#endif
PREFIX(float)
PREFIX(double)

// Both zeros select the replacement denominator. NaNs must reach
// the divide. No lane may divide by the original zero and blend later.
#ifndef DRIVER
#define DIVIDE(T) \
void divide_##T(T *restrict d, const T *a, const T *b, N n) { \
    for (N i = 0; i < n; ++i) d[i] = a[i] / (b[i] == 0 ? 1 : b[i]); \
}
#else
#define DIVIDE(T) \
void divide_##T(T *, const T *, const T *, N); \
static int check_divide_##T(T *end) { \
    T a[137], d[137], values[] = {0.0, -0.0, -INFINITY, 4.0, -2.0, NAN, INFINITY}; \
    for (N n = 0; n <= 137; ++n) { \
        T *b = end - n; \
        for (N i = 0; i < n; ++i) { a[i] = i & 1 ? -3.0 : 3.0; b[i] = values[i % 7]; } \
        feclearexcept(FE_ALL_EXCEPT); \
        divide_##T(d, a, b, n); \
        if (fetestexcept(FE_DIVBYZERO)) return 1; \
        for (N i = 0; i < n; ++i) { \
            T expected = a[i] / (b[i] == 0 ? 1 : b[i]); \
            if (isnan(expected) ? !isnan(d[i]) : d[i] != expected || signbit(d[i]) != signbit(expected)) return 1; \
        } \
    } \
    return 0; \
}
#endif
DIVIDE(float)
DIVIDE(double)

// Both streams cross inaccessible pages. Reverse the input so that
// the index vectors have opposite signs, and leave the next row unmapped.
#define ROW_BYTES 65536
#ifndef DRIVER
#define COLUMN(T) \
void column_##T(T *restrict dst, const T *restrict src, N n) { \
    const N step = ROW_BYTES / sizeof(T); \
    for (N i = 0; i < n; ++i) dst[step*i] = src[step*(n-i-1)] + 7; \
}
#else
#define COLUMN(T) \
void column_##T(T *, const T *, N); \
static int check_column_##T(N page) { \
    const N step = ROW_BYTES / sizeof(T), rows = 65, span = (rows + 1) * ROW_BYTES; \
    B *map = mmap(0, 2 * span, PROT_NONE, MAP_PRIVATE | MAP_ANON, -1, 0); \
    if (map == MAP_FAILED) return 1; \
    T *src = (T *)(map + page) - 1, *dst = (T *)(map + span + page) - 1; \
    for (N i = 0; i < rows; ++i) { \
        if (mprotect(map + i*ROW_BYTES, page, PROT_READ | PROT_WRITE) || \
            mprotect(map + span + i*ROW_BYTES, page, PROT_READ | PROT_WRITE)) return 2; \
        src[i*step] = (T)(i * 10000000007ul); \
    } \
    for (N n = 0; n <= rows; ++n) { \
        N off = (rows - n) * step; \
        for (N i = 0; i < rows; ++i) dst[i*step] = (T)-1; \
        column_##T(dst + off, src + off, n); \
        for (N i = 0; i < rows; ++i) { \
            T expected = i*step < off ? (T)-1 : src[(rows-1-i)*step + off] + 7; \
            if (dst[i*step] != expected) return 3; \
        } \
    } \
    return munmap(map, 2 * span) != 0; \
}
#endif
COLUMN(W)
COLUMN(D)

#ifdef DRIVER
// Anchor the search at either boundary. The last group can overlap
// the previous one, including when its only match is in the first lane.
#define SEARCH(T, value) \
static int search_##T(T *start, T *end) { \
    const N longer[] = {255, 263, 264, 265, 511, 512, 521}; \
    for (N k = 0; k < 132 + sizeof(longer) / sizeof(longer[0]); ++k) { \
      N n = k < 132 ? k : longer[k - 132]; \
      for (N j = 0; j <= n; ++j) { \
        for (N side = 0; side < 2; ++side) { \
            T *a = side ? start : end - n; \
            for (N i = 0; i < n; ++i) a[i] = i == j ? 17 : 81; \
            if (first_##T(a, n, 17) != j || first_other_##T(a, n, 81) != j || \
                last_##T(a, n, 17) != j || other_##T(a, n, 81) != j) { \
                fprintf(stderr, "search_%s n=%lu j=%lu side=%lu\n", #T, n, j, side); \
                return 1; \
            } \
            if (j < n) a[j] = value; \
            if (other_##T(a, n, 81) != j || last_##T(a, n, value) != ((value) == (value) ? j : n)) return 1; \
            if (first_##T(a, n, value) != ((value) == (value) ? j : n)) return 2; \
            if (j + 1 < n) a[j+1] = 17; \
            if (first_other_##T(a, n, 81) != j) return 3; \
        } \
      } \
    } \
    return 0; \
}
SEARCH(B, 0)
SEARCH(H, 0)
SEARCH(W, 0)
SEARCH(D, 0)
SEARCH(float, NAN)
SEARCH(double, NAN)

// Neither copied nor unused fields may be evaluated as floating
// point operands. Preserve the sign of zero and signaling NaN bits.
#include <string.h>
static int mixed_bits(void) {
    double a[3*67], b[3*67], d[3*67];
    D snan = 0x7ff0000000000123UL;
    for (N i = 0; i < 3*67; i += 3) {
        a[i] = i;
        memcpy(&a[i+1], &snan, 8);
        a[i+2] = b[i+1] = 1.0;
        b[i] = -0.0;
        b[i+2] = 1.0;
    }
    feclearexcept(FE_ALL_EXCEPT);
    mixed_double(d, a, b, 67);
    if (fetestexcept(FE_INVALID)) return 1;
    for (N i = 0; i < 3*67; i += 3) {
        if (d[i] != i+1 || memcmp(&d[i+1], &a[i+1], 8) || memcmp(&d[i+2], &b[i], 8)) return 2;
    }
    return 0;
}

int main(int argc, char **argv) {
    long page = sysconf(_SC_PAGESIZE);
    if (page < 4096) return 10;
    if (ROW_BYTES % page == 0 && (check_column_W(page) || check_column_D(page))) return 25;
    // Two readable pages for inputs and three for the strided output,
    // each followed by a page with no permissions.
    B *p = mmap(0, 7 * page, PROT_NONE, MAP_PRIVATE | MAP_ANON, -1, 0);
    if (p == MAP_FAILED || mprotect(p, 2 * page, PROT_READ | PROT_WRITE) ||
        mprotect(p + 3 * page, 3 * page, PROT_READ | PROT_WRITE)) return 11;
    if (check_divide_float((float *)(p + 2 * page)) || check_divide_double((double *)(p + 2 * page))) return 21;
    if (search_B(p + 3 * page, p + 2 * page) ||
        search_H((H *)(p + 3 * page), (H *)(p + 2 * page)) ||
        search_W((W *)(p + 3 * page), (W *)(p + 2 * page)) ||
        search_float((float *)(p + 3 * page), (float *)(p + 2 * page)) ||
        search_double((double *)(p + 3 * page), (double *)(p + 2 * page)) ||
        search_D((D *)(p + 3 * page), (D *)(p + 2 * page))) return 20;
    if (scan_test((D *)(p + 2 * page), (D *)(p + 6 * page))) return 22;
    if (prefix_test_float((float *)(p + 2 * page), (float *)(p + 3 * page), (float *)(p + 6 * page)) ||
        prefix_test_double((double *)(p + 2 * page), (double *)(p + 3 * page), (double *)(p + 6 * page))) return 19;
    int gathered = check_gathers(p + 3 * page, p + 2 * page, (float *)(p + 6 * page));
    if (gathered) {
        fprintf(stderr, "gathered fields check=%d\n", gathered);
        return 40 + gathered;
    }
    if (mixed_bits()) return 22;
    for (N n = 0; n <= 145; ++n) {
        if (four_end((H *)(p + 2 * page), (H *)(p + 6 * page), n)) return 23;
#define ROW_CHECK(T, big, neg) do { \
            if (rows_test_##T((T *)(p + 2 * page), (T *)(p + 6 * page), n, big, neg)) { \
                fprintf(stderr, "rows_%s n=%lu\n", #T, n); \
                return 12; \
            } \
        } while (0)
        ROW_CHECK(B, 211, 57);
        ROW_CHECK(H, 59921, 12309);
        ROW_CHECK(W, 4294967295u, 97);
        if (check_sum_four((W *)(p + 2 * page), (W *)(p + 6 * page), n)) return 24;
        ROW_CHECK(D, ~0ul, 99ul);
        ROW_CHECK(float, 1e30f, -1e30f);
        ROW_CHECK(double, 1e30, -1e30);
#define RECORD_CHECK(T) do { \
            int check = records_test_##T((T *)(p + 2 * page), (T *)(p + 6 * page), n); \
            if (check) { \
                fprintf(stderr, "records_%s n=%lu check=%d\n", #T, n, check); \
                return 18; \
            } \
        } while (0)
        RECORD_CHECK(B);
        RECORD_CHECK(H);
        RECORD_CHECK(W);
        RECORD_CHECK(D);
        RECORD_CHECK(float);
        RECORD_CHECK(double);
#define GAP_CHECK(T) do { \
            T *end = (T *)(p + 6 * page); \
            if (gaps_test_##T##2(end, n) || gaps_test_##T##3(end, n) || gaps_test_##T##4(end, n)) { \
                fprintf(stderr, "gaps_%s n=%lu\n", #T, n); \
                return 13; \
            } \
        } while (0)
        GAP_CHECK(B);
        GAP_CHECK(H);
        GAP_CHECK(W);
        GAP_CHECK(D);
#define UPDATE_CHECK(T, gap) do { \
            if (update_test_##T((T *)(p + 2 * page), (T *)(p + 6 * page), n, gap, argc > 1)) { \
                fprintf(stderr, "update_%s n=%lu\n", #T, n); \
                return 14; \
            } \
        } while (0)
        UPDATE_CHECK(B, 251);
        UPDATE_CHECK(H, 65523);
        UPDATE_CHECK(W, 4294967251U);
        UPDATE_CHECK(D, ~37UL);
        UPDATE_CHECK(float, FLT_MAX);
        UPDATE_CHECK(double, DBL_MAX);
#define ORDERED_CHECK(T) do { \
            if (ordered_test_##T((T *)(p + 2 * page), n)) { \
                fprintf(stderr, "ordered_%s n=%lu\n", #T, n); \
                return 15; \
            } \
        } while (0)
        ORDERED_CHECK(B);
        ORDERED_CHECK(H);
        ORDERED_CHECK(W);
        ORDERED_CHECK(D);
        ORDERED_CHECK(float);
        ORDERED_CHECK(double);
    }
    // Every 16-lane predicate, then short tails and inaccessible suffixes
    // on both sides of each supported vector and unrolled group length.
    for (unsigned i = 0; i < 65536 + 1042; ++i) {
        // Four complete 16-lane groups reach the masked prefix loop
        // and test forwarding across several consecutive groups.
        N n = i < 65536 ? 65 : i < 66057 ? i - 65536 : 521;
        N valid = i < 66057 ? n : i - 66057;
        unsigned mask = i < 65536 ? i : (i & 1) ? 65535 : 0x92B1;
#define CHECK(T) do { \
            int rc = test_##T((T *)(p + 2 * page), (T *)(p + 6 * page), n, valid, mask); \
            if (rc) { \
                fprintf(stderr, "%s n=%lu valid=%lu mask=%x check=%d\n", #T, n, valid, mask, rc); \
                return rc; \
            } \
        } while (0)
        CHECK(B);
        CHECK(H);
        CHECK(W);
        CHECK(D);
    }
    return munmap(p, 7 * page);
}
#endif
