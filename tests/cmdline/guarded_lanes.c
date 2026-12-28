// Compile the kernels with Stogir and the scalar checks with the system
// compiler. Inactive suffixes can extend into the inaccessible page.
typedef unsigned long N;
typedef unsigned char B;
typedef unsigned short H;
typedef unsigned W;
typedef unsigned long D;

#ifndef DRIVER
#define KERNELS(T) \
void range_##T(T *restrict d, const T *a, const T *b, N n) { \
    for (N i = 0; i < n; ++i) d[i] = a[i] >= 7 && a[i] <= 80 ? b[i] : 0; \
} \
void merge_##T(T *restrict d, const T *a, const T *b, N n) { \
    for (N i = 0; i < n; ++i) d[i] = a[i] < 81 ? b[i] : 13; \
} \
void fill_##T(T *restrict d, const T *a, N n, T value) { \
    for (N i = 0; i < n; ++i) if (a[i] < 81) d[i] = value; \
} \
void copy_##T(T *restrict d, const T *a, const T *b, N n) { \
    for (N i = 0; i < n; ++i) if (a[i] < 81) d[i] = b[i]; \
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

#else
#include <sys/mman.h>
#include <unistd.h>
#include <stdio.h>

#define KERNELS(T) \
void range_##T(T *, const T *, const T *, N); \
void merge_##T(T *, const T *, const T *, N); \
void fill_##T(T *, const T *, N, T); \
void copy_##T(T *, const T *, const T *, N); \
N last_##T(const T *, N, T); \
N other_##T(const T *, N, T); \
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
    fill_##T(d, a, n, 239); \
    for (N i = 0; i < valid; ++i) if (d[i] != (a[i] == 81 ? 112 : 239)) return 4; \
    copy_##T(d, a, b, n); \
    for (N i = 0; i < valid; ++i) if (d[i] != (a[i] == 81 ? 112 : b[i])) return 5; \
    return 0; \
}
#endif

KERNELS(B)
KERNELS(H)
KERNELS(W)
KERNELS(D)

#ifdef DRIVER
int main(void) {
    long page = sysconf(_SC_PAGESIZE);
    if (page < 4096) return 10;
    B *p = mmap(0, 6 * page, PROT_NONE, MAP_PRIVATE | MAP_ANON, -1, 0);
    if (p == MAP_FAILED || mprotect(p, 2 * page, PROT_READ | PROT_WRITE) ||
        mprotect(p + 3 * page, 2 * page, PROT_READ | PROT_WRITE)) return 11;
    // Every 16-lane predicate, then short tails and inaccessible suffixes
    // on both sides of each supported vector and unrolled group length.
    for (unsigned i = 0; i < 65536 + 1042; ++i) {
        N n = i < 65536 ? 33 : i < 66057 ? i - 65536 : 521;
        N valid = i < 66057 ? n : i - 66057;
        unsigned mask = i < 65536 ? i : (i & 1) ? 65535 : 0x92B1;
#define CHECK(T) do { \
            int rc = test_##T((T *)(p + 2 * page), (T *)(p + 5 * page), n, valid, mask); \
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
    return munmap(p, 6 * page);
}
#endif
