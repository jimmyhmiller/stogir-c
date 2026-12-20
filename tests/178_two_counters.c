// Records of one array reached by two counters, some of which wrap round.
#include <stdio.h>
#include <string.h>
struct r {
    double x, y, m;
    unsigned a, b;
    short s;
    double v;
    long w;
};
struct r A[64], *volatile P = A;
__attribute__((noinline)) double f1(struct r *b, int n) {
    double t = 0;
    for (int i = 0; i < n; i++)
        for (int j = i + 1; j < n; j++) {
            b[i].v += b[j].m * b[i].x;
            b[i].x -= b[j].m;
            b[j].v += b[i].m + b[j].x;
            t += b[j].m + b[i].m;
        }
    return t;
}
__attribute__((noinline)) double f2(struct r *b, int n) {
    double t = 0;
    for (int i = 0; i < n; i++)
        for (int j = i; j < n; j++) {
            b[i].m += b[j].x;
            b[j].x += b[i].m * .5;
            b[i].a += b[j].b;
            b[j].b -= b[i].a;
            t += b[j].m + b[i].a;
        }
    return t;
}
__attribute__((noinline)) double f3(struct r *b, unsigned n, unsigned k) {
    double t = 0;
    for (unsigned i = k; i < n; i++)
        for (unsigned j = i + 1; j < n; j++) {
            b[i].m += b[j].x;
            b[j].m += b[i].x;
            t += b[j].m - b[i].m;
            b[j].w += b[i].m > b[j].x;
        }
    return t;
}
__attribute__((noinline)) double f4(struct r *b, long n) {
    double t = 0;
    for (long i = 0; i < n; i++)
        for (long j = i - 2; j <= n; j += 3)
            if (j >= 0) {
                b[i].m += b[j].x;
                b[j].m += b[i].x;
                t += b[j].m - b[i].m;
                b[i].s += b[j].a;
                b[j].a ^= b[i].s;
            }
    return t;
}
__attribute__((noinline)) double f5(struct r *b, int n, int s) {
    double t = 0;
    for (unsigned long i = 0; i < (unsigned long)(long)n; i += 0x2492492492492493ul) {
        b[i % 64].m += 1;
        t += b[s].x;
        b[i % 64].x += b[s].m;
    }
    return t;
}
int main() {
    for (int i = 0; i < 64; i++) {
        A[i].x = i * .25;
        A[i].y = i;
        A[i].m = 1 + i % 5;
        A[i].a = i * 7;
        A[i].b = i * 3;
        A[i].s = i;
        A[i].v = 0;
        A[i].w = i;
    }
    double t = f1(P, 60);
    t += f2(P, 60);
    t += f3(P, 60, 3);
    t += f4(P, 60);
    t += f5(P, 60, 5);
    unsigned long h = 0;
    unsigned char *q = (void *)A;
    for (int i = 0; i < 64; i++)
        printf("%a %a %a %u %u %d %a %ld\n", A[i].x, A[i].y, A[i].m, A[i].a, A[i].b, A[i].s, A[i].v, A[i].w);
    printf("%a\n", t);
}
