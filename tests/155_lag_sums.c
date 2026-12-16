// Lags are independent, successive samples for one lag are not.
// A change of addition order can lose the deliberately small terms.
extern int puts(const char *);
#define KEEP __attribute__((noinline))
#define UPDATE(j) y[j] += (double)x[i] * (double)x[i - (j)]
#define FOUR(k) UPDATE(k); UPDATE(k + 1); UPDATE(k + 2); UPDATE(k + 3)

KEEP void row4(const float *x, unsigned n, double *y)
{
    for (int i = 3; i < (int)n; i++) {
        FOUR(0);
    }
}

KEEP void row8(const float *x, unsigned n, double *y)
{
    for (int i = 8; i < (int)n; i++)
        for (int j = 0; j < 8; ++j)
            UPDATE(j);
}

KEEP int row12(const float *x, unsigned n, double *y)
{
    int i = 12;
    for (; i < (int)n; ++i) {
        FOUR(0); FOUR(4); FOUR(8);
    }
    return i;
}

KEEP void row16(const float *x, unsigned n, double *y)
{
    for (int i = 16; i < (int)n; ++i) {
        FOUR(0); FOUR(4); FOUR(8); FOUR(12);
    }
}

KEEP void observed(const volatile float *x, unsigned n, double *y)
{
    for (int i = 4; i < (int)n; ++i) {
        FOUR(0);
    }
}

KEEP void mixed(const float *x, unsigned n, double *y)
{
    for (int i = 4; i < (int)n; ++i) {
        UPDATE(0); UPDATE(1); UPDATE(2);
        y[3] += (double)x[i] * x[i - 2];
    }
}

KEEP void ordered(const float *x, unsigned n, double *y)
{
    for (int i = 4; i < (int)n; ++i) {
        FOUR(0);
        y[0] *= 0.5;
    }
}

static KEEP void reference(const volatile float *x, int first, int n,
                           volatile double *y, int size)
{
    for (int i = first; i < n; ++i)
        for (int j = 0; j < size; ++j)
            UPDATE(j);
}

static unsigned long long bits(double v)
{
    unsigned long long u;
    __builtin_memcpy(&u, &v, sizeof u);
    return u;
}

int main(void)
{
    float data[280];
    double got[20], want[20];
    const float scale[] = {1.0f, -0x1p42f, 0x1p-45f, 0.25f, -1.0f, 0x1p-4f, -0.0f};
    row4(0, 0, 0);
    row16(0, ~0u, 0);
    for (int j = 0; j < 280; ++j)
        data[j] = (float)((j * 739) % 313 - 156) * scale[j % 7];
    for (int size = 4; size <= 16; size += 4)
        for (int n = -1; n <= 257; ++n) {
            const float *x = data + (n & 3);
            for (int k = 0; k < 20; ++k)
                got[k] = want[k] = (k - 3) * 1.25;
            int first = size == 4 ? 3 : size;
            reference(x, first, n, want + 1, size);
            switch (size) {
            case 4: row4(x, n, got + 1); break;
            case 8: row8(x, n, got + 1); break;
            case 12:
                if (row12(x, n, got + 1) != (n <= 12 ? 12 : n)) return 1;
                break;
            case 16: row16(x, n, got + 1); break;
            }
            for (int k = 0; k < 20; ++k)
                if (bits(got[k]) != bits(want[k])) return 2;
        }
    puts("ok");
    return 0;
}
