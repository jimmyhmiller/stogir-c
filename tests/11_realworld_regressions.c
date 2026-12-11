/* SSIZE_MAX and pthreads are POSIX, not ISO C: ask for them, as portable code does. */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <limits.h>
#include <pthread.h>

/* 1. #ifdef on dynamic predefined macros (C11 6.10.8.1) */
#ifndef __DATE__
#error "__DATE__ must satisfy #ifdef"
#endif
#ifndef __TIME__
#error "__TIME__ must satisfy #ifdef"
#endif

/* 2. POSIX limits from SDK via #include_next <limits.h> */
static long check_limits(void) {
    return (SSIZE_MAX == LONG_MAX) ? 1 : 0;
}

/* 3. Multithreaded _Thread_local & __thread */
_Thread_local int tls_init = 42;
static __thread long tls_zero;

static void *tls_worker(void *arg) {
    int id = *(int *)arg;
    if (tls_init != 42 || tls_zero != 0) return (void *)1;
    tls_init += id * 10;
    tls_zero = id * 100;
    return (void *)(long)(tls_init + tls_zero);
}

/* 4. GNU flexible array member static struct initializer (CPython empty_keys_struct) */
struct FlexBuf {
    int64_t tag;
    int8_t indices[];
};
static struct FlexBuf flex_static = {
    777,
    { -1, -1, -2, 5, -1, -1, 12, -1 }
};
static int64_t sentinel_after_flex = 0x123456789abcdef0LL;

/* 5. Parenthesized string-literal array initializers (CPython _PyASCIIObject_INIT) */
struct AsciiWrap {
    int len;
    uint8_t data[18];
};
static struct AsciiWrap wrapped_id = {
    .len = 17,
    .data = ("n_sequence_fields")
};

/* 6. Constant address expression with struct array-member decay + pointer sub (CPython pymalloc) */
struct PoolBox {
    void *used[8];
};
static struct PoolBox pool_box = {
    .used = {
        (void *)((uint8_t *)&(pool_box.used[0]) - 16),
        (void *)((uint8_t *)&(pool_box.used[2]) - 16),
        (void *)((uint8_t *)&(pool_box.used[4]) - 16),
        (void *)((uint8_t *)&(pool_box.used[6]) - 16),
    }
};

/* 7. Parenthesized function-pointer parameter declarator (C11 6.7.6.3p8, CPython pegen.c) */
static int double_it(int x) { return x * 2; }
static int apply_fn(int (func)(int), int v) {
    return func(v) + 1;
}

/* 8. Unsigned enum bitfields (QuickJS JSClosureTypeEnum) */
enum SmallKind { SK_A = 0, SK_B = 1, SK_C = 2, SK_D = 3 };
struct PackedKind {
    enum SmallKind kind : 2;
    unsigned int rest : 6;
};

/* 9. Unsigned switch controlling expr with negative case constant (C11 6.8.4.2p5) */
static int switch_u32_neg(uint32_t tag) {
    switch (tag) {
        case -1: return 101;
        case -7: return 107;
        case 0:  return 100;
        default: return -1;
    }
}

/* 10. GNU computed goto dispatch table */
static int run_vm(const int *ops, int n) {
    static const void *tbl[] = { &&OP_ADD, &&OP_MUL, &&OP_DONE };
    int acc = 1, ip = 0;
    goto *tbl[ops[ip++]];
OP_ADD:
    acc += ops[ip++];
    goto *tbl[ops[ip++]];
OP_MUL:
    acc *= ops[ip++];
    goto *tbl[ops[ip++]];
OP_DONE:
    return acc;
}

/* 11. C11 6.7.4p7 inline + non-inline prototype & __sync_* & __builtin_bzero */
int ext_inline_fn(int x);
inline int ext_inline_fn(int x) { return x + 5; }

/* 11. Fuzzer regressions: compound-assign RHS side effects & __atomic_compare_exchange_n */
static uint64_t g_ca = 0x1000ULL;
static uint64_t ca_mutate_rhs(void) {
    g_ca = 0x2000ULL;
    return 0x55ULL;
}

static int switch_i64_extremes(int64_t x) {
    switch (x) {
        case (-9223372036854775807LL - 1LL): return 1;
        case 9223372036854775807LL: return 2;
        case 0x100000001LL: return 3;
        default: return 4;
    }
}

int main(void) {
    /* TLS */
    pthread_t t1, t2;
    int id1 = 1, id2 = 2;
    void *r1 = NULL, *r2 = NULL;
    tls_init = 99;
    pthread_create(&t1, NULL, tls_worker, &id1);
    pthread_create(&t2, NULL, tls_worker, &id2);
    pthread_join(t1, &r1);
    pthread_join(t2, &r2);
    printf("tls=%d,%ld,%ld\n", tls_init, (long)r1, (long)r2);

    /* Limits & DATE/TIME format length (C11 6.10.8.1: 11 and 8 chars) */
    printf("lim=%ld dt=%zu,%zu\n", check_limits(), strlen(__DATE__), strlen(__TIME__));

    /* Flexible array member static init */
    printf("fam=%lld:%d,%d,%d,%d,%d,%lld\n",
           (long long)flex_static.tag,
           (int)flex_static.indices[0], (int)flex_static.indices[2],
           (int)flex_static.indices[3], (int)flex_static.indices[6],
           (int)flex_static.indices[7], (long long)sentinel_after_flex);

    /* Parenthesized string init */
    printf("pstr=%d:%s\n", wrapped_id.len, (const char *)wrapped_id.data);

    /* EMember array decay in constant initializer */
    ptrdiff_t d0 = (uint8_t *)pool_box.used[0] - (uint8_t *)&pool_box.used[0];
    ptrdiff_t d1 = (uint8_t *)pool_box.used[1] - (uint8_t *)&pool_box.used[0];
    ptrdiff_t d2 = (uint8_t *)pool_box.used[2] - (uint8_t *)&pool_box.used[0];
    printf("pool=%td,%td,%td\n", d0, d1, d2);

    /* Parenthesized fn param */
    printf("fnparam=%d\n", apply_fn(double_it, 20));

    /* Unsigned enum bitfield */
    struct PackedKind pk = { SK_D, 15 };
    printf("ebit=%d,%u\n", (int)pk.kind, pk.rest);

    /* Unsigned switch with negative cases */
    printf("sw=%d,%d,%d,%d\n",
           switch_u32_neg((uint32_t)-1),
           switch_u32_neg((uint32_t)-7),
           switch_u32_neg(0),
           switch_u32_neg(42));

    /* Computed goto */
    int prog[] = { 0, 10, 1, 3, 0, 7, 2 };
    printf("vm=%d\n", run_vm(prog, 7));

    /* __sync_* & __builtin_bzero & C11 inline */
    int acc = 10;
    int old = __sync_fetch_and_add(&acc, 5);
    int swapped = __sync_bool_compare_and_swap(&acc, 15, 30);
    char zbuf[16];
    memset(zbuf, 0x55, sizeof(zbuf));
    __builtin_bzero(zbuf, sizeof(zbuf));
    int zsum = 0;
    for (int i = 0; i < 16; i++) zsum += zbuf[i];
    printf("misc=%d,%d,%d,%d,%d\n", old, swapped, acc, zsum, ext_inline_fn(7));

    /* Fuzzer regressions */
    g_ca ^= ca_mutate_rhs();
    uint64_t atom_v = 100, atom_exp = 100, atom_des = 250;
    int ok1 = __atomic_compare_exchange_n(&atom_v, &atom_exp, 150, 0, __ATOMIC_SEQ_CST, __ATOMIC_RELAXED);
    uint64_t bad_exp = 99;
    int ok2 = __atomic_compare_exchange(&atom_v, &bad_exp, &atom_des, 0, __ATOMIC_SEQ_CST, __ATOMIC_RELAXED);
    printf("fuzz_reg=%llx,%d,%llu,%d,%llu,%d,%d,%d,%d\n",
           (unsigned long long)g_ca, ok1, (unsigned long long)atom_v, ok2, (unsigned long long)bad_exp,
           switch_i64_extremes(-9223372036854775807LL - 1LL),
           switch_i64_extremes(9223372036854775807LL),
           switch_i64_extremes(0x100000001LL),
           switch_i64_extremes(0));
    return 0;
}
