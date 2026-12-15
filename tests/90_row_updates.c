// Adjacent outer iterations may be fused only when later reads cannot
// observe earlier writes, including a scalar load outside the inner loop.
#include <stdio.h>
#include <string.h>

#define KEEP static __attribute__((noinline))
KEEP void update(double *c, double *a, double *b, int rows, int cols, int stride)
{
    for (int k = 0; k < rows; k++) {
        double scale = a[k];
        double *src = b + k * stride;
        for (int j = 0; j < cols; j++)
            c[j] += src[j] * scale;
    }
}

KEEP void diff(float *c, float *b, int rows, int cols)
{
    for (int k = 0; k < rows; k++) {
        float *src = b + k * cols;
        for (int j = 0; j < cols; j++)
            c[j] = c[j] - src[j];
    }
}

KEEP void varying(double *c, double *b)
{
    for (int k = 0; k < 8; k++) {
        double *dst = c + k;
        double *src = b + 32 * k;
        for (int j = 0; j < 32; j++)
            dst[j] += src[j];
    }
}

static double d[1024], ref[1024];
static float f[1024], rf[1024];

static int check(int rows, int cols, int dst, int a, int b, int stride)
{
    for (int i = 0; i < 1024; ++i)
        rf[i] = f[i] = ref[i] = d[i] = ((i * 7 + 2) % 13 - 6) * 0.125;
    for (int k = 0; k < rows; ++k) {
        double s = ref[a + k];
        for (int j = 0; j < cols; ++j) {
            ref[dst + j] += ref[b + k * stride + j] * s;
            rf[dst + j] -= rf[b + k * cols + j];
        }
    }
    update(d + dst, d + a, d + b, rows, cols, stride);
    diff(f + dst, f + b, rows, cols);
    return memcmp(d, ref, sizeof d) || memcmp(f, rf, sizeof f);
}

int main(void)
{
    int sizes[] = {-1, 0, 1, 8, 15, 16, 17, 24, 31, 32, 48, 63, 64, 65};
    for (int i = 0; i < (int)(sizeof sizes / sizeof *sizes); ++i) {
        for (int rows = -1; rows <= 12; ++rows) {
            int n = sizes[i];
            if (check(rows, n, 900, 984, 16, 67) ||
                check(rows, n, 343, 988, 12, 64) ||
                check(rows, n, 100, 94, 190, 61) ||
                check(rows, n, 100, 153, 189, 65) ||
                check(rows, n, 100, 0, 100, 0) ||
                check(rows, n, 732, 900, 17, 65)) {
                printf("mismatch %d %d\n", rows, n);
                return 1;
            }
        }
    }
    for (int k = 0; k < 8; ++k)
        for (int j = 0; j < 32; ++j)
            ref[k + j] += ref[256 + k * 32 + j];
    varying(d, d + 256);
    if (memcmp(d, ref, sizeof d)) return 2;
    puts("ok");
    return 0;
}
