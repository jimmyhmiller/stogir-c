// SPDX-License-Identifier: GPL-2.0
// Exercise the objects already built by Kbuild. A userspace process
// cannot read the kernel's per-task stack guard through SP_EL0.
#include <linux/module.h>
#include <asm/neon.h>
#include <asm/simd.h>

extern u64 crc64_nvme_neon(u64, const u8 *, size_t);

struct variant {
    void (*generate)(int, unsigned long, void **);
    void (*update)(int, int, int, unsigned long, void **);
};

#define DECLARE(N) \
    extern void raid6_neon##N##_gen_syndrome_real(int, unsigned long, void **); \
    extern void raid6_neon##N##_xor_syndrome_real(int, int, int, unsigned long, void **)
DECLARE(1);
DECLARE(2);
DECLARE(4);
DECLARE(8);
#define PAIR(N) { raid6_neon##N##_gen_syndrome_real, raid6_neon##N##_xor_syndrome_real }
static const struct variant routines[] = { PAIR(1), PAIR(2), PAIR(4), PAIR(8) };

enum { WIDTH = 4096, PAGES = 36 };
static u8 data[PAGES][WIDTH] __aligned(WIDTH);

static u64 reference_crc(u64 crc, const u8 *p, int bytes)
{
    for (int i = 0; i < bytes; i++) {
        crc ^= p[i];
        for (int bit = 0; bit < 8; bit++)
            crc = (crc >> 1) ^ (0x9a6c9329ac4bc9b5ULL & -(crc & 1));
    }
    return crc;
}

// After the XOR update only the first 'kept' data blocks contribute.
static int compare_parity(int blocks, int kept)
{
    for (int column = 0; column < WIDTH; column++) {
        u8 p = 0, q = 0;
        for (int i = kept - 1; i >= 0; i--) {
            p ^= data[i][column];
            q = (q << 1) ^ ((q & 128) ? 29 : 0) ^ data[i][column];
        }
        if (p != data[blocks][column] || q != data[blocks + 1][column])
            return column;
    }
    return -1;
}

static int verify(void)
{
    void *pages[PAGES];
    u32 seed = 1;

    for (int i = 0; i < PAGES; i++) {
        pages[i] = data[i];
        for (int j = 0; j < WIDTH; j++) {
            seed = seed * 1664525U + 1013904223U;
            data[i][j] = seed >> 24;
        }
    }
    for (int n = 1; n < 240; n++) {
        const u8 *p = data[0] + n % 16;
        u64 start = ((u64)seed << 32) | n;
        if (reference_crc(start, p, 16 * n) != crc64_nvme_neon(start, p, 16 * n)) {
            pr_err("CRC64 mismatch at length %d\n", 16 * n);
            return -EINVAL;
        }
    }
    for (int k = 0; k < ARRAY_SIZE(routines); k++) {
        for (int n = 2; n < PAGES - 2; n++) {
            int column;
            routines[k].generate(n + 2, WIDTH, pages);
            column = compare_parity(n, n);
            if (column < 0) {
                routines[k].update(n + 2, n / 2, n - 1, WIDTH, pages);
                column = compare_parity(n, n / 2);
            }
            if (column >= 0) {
                pr_err("RAID6 neon%d mismatch at %d blocks, column %d\n", 1 << k, n, column);
                return -EINVAL;
            }
        }
    }
    return 0;
}

static int __init run_checks(void)
{
    struct user_fpsimd_state state;
    int result;

    if (!may_use_simd())
        return -EBUSY;
    kernel_neon_begin(&state);
    result = verify();
    kernel_neon_end(&state);
    if (!result)
        pr_info("CRC64 and RAID6 NEON checks passed\n");
    return result;
}

static void __exit finish_checks(void) {}
module_init(run_checks);
module_exit(finish_checks);
MODULE_DESCRIPTION("Compare arm64 CRC64 and RAID6 objects with scalar results");
MODULE_LICENSE("GPL");
