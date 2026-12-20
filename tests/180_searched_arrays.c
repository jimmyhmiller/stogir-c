// Arrays with names, walked by one counter and filled by another: the address after a loop,
// callees that are given several such arrays, and more rows at once than registers.
#include <stdio.h>
struct G {
    float a[320];
    int gap[3];
    float b[320];
} gd;
struct complex {
    float rp, ip;
} z[65], w[65], e[33];
int n = 3;
__attribute__((noinline)) int seen(float *a, float *b) {
    int c = 0;
    for (int i = 0; i < 320; i++) c += a[i] > b[i];
    return c;
}
__attribute__((noinline)) int scattered(void) {
    int t = 0;
    for (int l = 0; l < n; l++) {
        int j = -1;
        for (int i = 0; i < 320; i++)
            if (gd.a[i] > 0.f) {
                j++;
                gd.a[i] = gd.b[j];
            }
        t += seen(gd.a, gd.b) + j;
    }
    return t;
}
__attribute__((noinline)) int gathered(int m) {
    int t = 0;
    for (int l = 0; l < n; l++) {
        int j = -1;
        for (int i = 0; i < m; i++)
            if (gd.b[i] > 0.f) {
                j++;
                gd.a[j] = gd.b[i];
            }
        t += seen(gd.a, gd.b) + j;
    }
    return t;
}
void fft(int n, struct complex z[], struct complex w[], struct complex e[], float by) {
    int i, j, k, l, m = n / 2, index;
    l = 1;
    do {
        k = 0;
        j = l;
        i = 1;
        do {
            do {
                w[i + k].rp = z[i].rp + z[m + i].rp;
                w[i + k].ip = z[i].ip + z[m + i].ip;
                w[i + j].rp = e[k + 1].rp * (z[i].rp - z[i + m].rp) - e[k + 1].ip * (z[i].ip - z[i + m].ip);
                w[i + j].ip = e[k + 1].rp * (z[i].ip - z[i + m].ip) + e[k + 1].ip * (z[i].rp - z[i + m].rp);
                i++;
            } while (i <= j);
            k = j;
            j = k + l;
        } while (j <= m);
        index = 1;
        do {
            z[index] = w[index];
            index++;
        } while (index <= n);
        l = l + l;
    } while (l <= m);
    for (i = 1; i <= n; i++) {
        z[i].rp = by * z[i].rp;
        z[i].ip = -by * z[i].ip;
    }
}
__attribute__((noinline)) void rows(int rows, int cols, int **a, int **b, int **to) {
    for (int i = 0; i < rows; i++)
        for (int j = 0; j < cols; j++) {
            int v = 0;
            for (int k = 0; k < 10; k++) v += a[i][k] * b[k][j];
            to[i][j] = v;
        }
}
__attribute__((noinline)) void cleared(int *p, short *q, char *r, long *s, int i, unsigned j, long k) {
    p[i] = 0;
    q[j] = 0;
    r[k] = 0;
    s[i] = 0;
    p[j + 1] = 0;
    s[k] = 0;
}
int main(void) {
    for (int i = 0; i < 320; i++) {
        gd.a[i] = i % 3 - 1;
        gd.b[i] = i % 5 - 2;
    }
    printf("%d %d", scattered(), gathered(320));
    printf(" %d\n", gathered(7));
    for (int i = 0; i < 65; i++) {
        z[i].rp = i * 3 % 7;
        z[i].ip = i % 5;
    }
    for (int i = 0; i < 33; i++) {
        e[i].rp = 1 - i * .03125f;
        e[i].ip = i * .03125f;
    }
    for (int i = 0; i < 4; i++) fft(64, z, w, e, .0625f);
    for (int i = 0; i < 65; i += 9) printf("%g %g ", z[i].rp, z[i].ip);
    printf("\n");
    static int m[3][10][10];
    int *p[3][10];
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 10; j++) {
            p[i][j] = m[i][j];
            for (int k = 0; k < 10; k++) m[i][j][k] = i * j + k * 3 - 5;
        }
    rows(10, 10, p[0], p[1], p[2]);
    int t = 0;
    for (int i = 0; i < 100; i++) t = t * 7 % 100003 + m[2][i / 10][i % 10];
    printf("%d\n", t);
    int a[9] = {1, 2, 3, 4, 5, 6, 7, 8, 9};
    short b[4] = {1, 2, 3, 4};
    char c[4] = {1, 2, 3, 4};
    long d[4] = {1, 2, 3, 4};
    cleared(a + 1, b, c, d + 1, -1, 2, 1);
    for (int i = 0; i < 9; i++) printf("%d ", a[i]);
    for (int i = 0; i < 4; i++) printf("%d %d %ld ", b[i], c[i], d[i]);
    printf("\n");
}
