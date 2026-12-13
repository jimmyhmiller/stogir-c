// The read-only object must be loaded without an attempted store, even
// when a load needs two registers. CAS retries must not repeat side effects.
// link-linux: -latomic -lpthread
#include <stdio.h>
#include <pthread.h>
#include <stdatomic.h>
#ifdef __linux__
#include <stdlib.h>
#include <unistd.h>
#include <sys/mman.h>
#endif

typedef unsigned long long u64;
static const _Atomic u64 readonly = 0xfedcba9876543210ULL;
static _Atomic u64 counter;
static _Atomic int scaled;
static _Thread_local int address_calls, operand_calls;

static _Atomic int *target(void) {
    ++address_calls;
    return &scaled;
}

static double increment(void) {
    ++operand_calls;
    return 1.25;
}

static void *worker(void *unused) {
    for (int i = 0; i < 12000; i++) {
        counter++;
        *target() += increment();
    }
    return address_calls == 12000 && operand_calls == 12000 ? 0 : (void *)1;
}

int main(void) {
#ifdef __linux__
    size_t size = sysconf(_SC_PAGESIZE);
    _Atomic u64 *page = aligned_alloc(size, size);
    if (!page) return 4;
    atomic_init(page, readonly);
    if (mprotect(page, size, PROT_READ)) return 5;
    const volatile _Atomic u64 *p = page;
#else
    const volatile _Atomic u64 *p = &readonly;
#endif
    printf("%llx %llx\n", *p, atomic_load_explicit(p, memory_order_relaxed));
#ifdef __linux__
    if (mprotect(page, size, PROT_READ | PROT_WRITE)) return 6;
    free(page);
#endif
    counter = 0xffffffe0ULL;
    pthread_t threads[4];
    for (int i = 0; i < 4; ++i)
        if (pthread_create(&threads[i], 0, worker, 0)) return 1;
    for (int i = 0; i < 4; ++i) {
        void *status;
        if (pthread_join(threads[i], &status) || status) return 2;
    }
    if (counter != 0xffffffe0ULL + 48000 || scaled != 48000) return 3;
    u64 before = counter++;
    u64 after = (counter ^= 0x1020304050607080ULL);
    printf("%d %llx %llx %llx\n", scaled, before, after, counter);
}
