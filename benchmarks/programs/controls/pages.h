/* Diagnostic control for the five single-threaded allocation benchmarks.
   Keep placement and reuse identical while requesting small or large pages.
   No realloc, no release to the OS before exit, 256 MiB maximum. */
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>

struct bench_header {
    size_t units;
    struct bench_header *next;
};
static struct bench_header *bench_free_list[128];
static unsigned char *bench_arena;
static size_t bench_taken;

static void *bench_alloc(size_t n) {
    const size_t page = 2ul << 20;
    const size_t capacity = 256ul << 20;
    const size_t unit = sizeof(struct bench_header);
    if (!bench_arena) {
        void *raw = mmap(NULL, capacity + page, PROT_READ | PROT_WRITE,
                         MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        if (raw == MAP_FAILED) exit(81);
        bench_arena = (unsigned char *)(((unsigned long)raw + page - 1) & ~(page - 1));
        int policy = BENCH_LARGE_PAGES ? MADV_HUGEPAGE : MADV_NOHUGEPAGE;
        if (madvise(bench_arena, capacity, policy)) exit(82);
    }
    if (n > capacity) exit(83);
    size_t units = 1 + (n + unit - 1) / unit;
    struct bench_header *p;
    if (units < 128 && bench_free_list[units]) {
        p = bench_free_list[units];
        bench_free_list[units] = p->next;
    } else {
        if (bench_taken + units * unit > capacity) exit(84);
        p = (struct bench_header *)(bench_arena + bench_taken);
        p->units = units;
        bench_taken += units * unit;
    }
    return p + 1;
}

static void bench_release(void *ptr) {
    if (!ptr) return;
    struct bench_header *p = (struct bench_header *)ptr - 1;
    if (p->units < 128) {
        p->next = bench_free_list[p->units];
        bench_free_list[p->units] = p;
    }
}

static void *bench_zero(size_t n, size_t width) {
    if (width && n > (256ul << 20) / width) exit(85);
    return memset(bench_alloc(n * width), 0, n * width);
}

#define malloc bench_alloc
#define free bench_release
#define calloc bench_zero
