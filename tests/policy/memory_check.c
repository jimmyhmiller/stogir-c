/* Compile the oracle separately with the system compiler, -fno-builtin.
 * Compare user-visible results and every byte of the destination. */
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

void *run_copy(void *, const void *, size_t);
void *run_move(void *, const void *, size_t);
void *run_set(void *, int, size_t);
void discard_copy(void *, const void *, size_t);
int run_cmp(const void *, const void *, size_t);
size_t run_span(const char *, const char *);

static int sign(int x) { return (x > 0) - (x < 0); }

static unsigned char *page(size_t n) {
    unsigned char *p = mmap(NULL, 3 * n, PROT_NONE, MAP_ANON | MAP_PRIVATE, -1, 0);
    assert(p != MAP_FAILED && mprotect(p + n, n, PROT_READ | PROT_WRITE) == 0);
    return p + n;
}

int main(int argc, char **argv) {
    (void)argv;
    unsigned char a[512], b[512], ref[512];
    for (int i = 0; i < 512; ++i) a[i] = (unsigned char)(i * 53 + 113);
    if (argc > 1) {
        /* Train every site with a narrow distribution. The real checks use
         * larger sizes, other offsets, other values and different strings. */
        for (int i = 0; i < 30000; ++i) {
            size_t n = 4 + i % 12;
            run_copy(b, a, n);
            run_move(b + 1, b, n);
            run_set(b + 160, 17, n);
            discard_copy(b + 320, a, n);
            run_cmp(a, b, n);
            run_span("a sample string", "gh");
        }
        return 0;
    }
    size_t size = (size_t)sysconf(_SC_PAGESIZE);
    unsigned char *x = page(size), *y = page(size), *z = page(size);
    for (int n = 0; n <= 257; ++n) {
        for (int d = -65; d <= 65; ++d) {
            memcpy(b, a, sizeof a);
            memcpy(ref, a, sizeof a);
            memmove(ref + 90 + d, ref + 90, n);
            assert(run_move(b + 90 + d, b + 90, n) == b + 90 + d);
            assert(!memcmp(b, ref, sizeof b));
        }
        for (int off = 0; off < 16; ++off) {
            memset(b, 0, sizeof b);
            memset(ref, 0, sizeof ref);
            memcpy(ref + off, a + 15 - off, n);
            assert(run_copy(b + off, a + 15 - off, n) == b + off);
            assert(!memcmp(b, ref, sizeof b));
            int value = off * 1057 - 213;
            memset(ref + off, value, n);
            assert(run_set(b + off, value, n) == b + off);
            assert(!memcmp(b, ref, sizeof b));
        }
        if (n) {
            unsigned char *p = x + size - n, *q = y + size - n;
            memcpy(p, a, n);
            assert(run_set(q, -1, n) == q);
            for (int i = 0; i < n; ++i) assert(q[i] == 255);
            assert(run_move(q, p, n) == q && !memcmp(p, q, n));
            assert(run_copy(q, p, n) == q && run_cmp(p, q, n) == 0);
            discard_copy(z, p, n);
            assert(!memcmp(z, p, n));
            for (int i = 0; i < n; ++i) {
                q[i] ^= 0xad;
                assert(sign(run_cmp(p, q, n)) == sign(memcmp(p, q, n)));
                assert(sign(run_cmp(q, p, n)) == sign(memcmp(q, p, n)));
                q[i] ^= 0xad;
            }
        }
        unsigned char *s = x + size - n - 1;
        s[n] = 0;
        for (int i = 0; i < n; ++i) s[i] = (unsigned char)(1 + (i * 37 + 11) % 255);
        for (int len = 0; len <= 5; ++len) {
            unsigned char *q = z + size - len - 1;
            q[len] = 0;
            for (int j = 0; j < 64; ++j) {
                for (int i = 0; i < len; ++i) q[i] = (unsigned char)(1 + (i * 71 + j * 11) % 255);
                assert(run_span((char *)s, (char *)q) == strcspn((char *)s, (char *)q));
            }
        }
    }
    assert(munmap(x - size, 3 * size) == 0);
    assert(munmap(y - size, 3 * size) == 0);
    assert(munmap(z - size, 3 * size) == 0);
    puts("ok");
}
