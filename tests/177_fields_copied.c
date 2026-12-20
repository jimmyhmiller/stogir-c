// Records copied whole, of which a few fields are read, or written, before or after the copy.
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
struct T {
    float *v;
    float dx, m;
    int n;
};
struct P {
    struct T t;
    int a, b;
    double c;
    char s[40];
    short q;
    unsigned char u;
    long z[10];
};
__attribute__((noinline)) double f(struct P *p, int *o, int n) {
    struct P c = *p;
    double t = 0;
    for (int i = 0; i < n; i++) {
        o[i % 9] += c.a;
        t += c.t.v[i & 3] * c.t.dx + c.c;
        if (i < c.b) p->b++;
    }
    return t + c.u - c.q;
}
static float in(struct T t, float x) {
    if (x > t.m) return t.dx;
    return t.v[(int)x % t.n];
}
__attribute__((noinline)) double g(struct P *p, float *r, int n) {
    struct P c = *p;
    double t = 0;
    for (int i = 0; i < n; i++) {
        r[i % 7] = i;
        t += in(c.t, r[(i * 3) % 7]);
    }
    c.a = n;
    t += c.a;
    return t + c.z[3];
}
__attribute__((noinline)) long h(struct P *p, struct P *q, int n) {
    struct P c;
    memset(&c, 1, sizeof c);
    if (n & 1) c = *p;
    else c = *q;
    long t = 0;
    for (int i = 0; i < n; i++) {
        q->a++;
        p->z[2] += 3;
        t += c.a * c.z[2];
        if (i == 3) c = *p;
        c.b += i;
    }
    return t + c.b + c.u;
}
__attribute__((noinline)) long k(struct P *p, int n) {
    struct P c = *p, d;
    d = c;
    p->a = 99;
    p->u = 3;
    d.z[1] = n;
    return d.a + d.u + d.z[1] + c.z[1] + *(int *)((char *)&d + offsetof(struct P, c));
}
int main() {
    struct P p;
    memset(&p, 0, sizeof p);
    float v[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    p.t = (struct T){v, .5, 5, 3};
    p.a = 7;
    p.b = 9;
    p.c = 1.25;
    p.q = -4;
    p.u = 200;
    for (int i = 0; i < 10; i++) p.z[i] = i * i + 5;
    struct P q = p;
    q.a = 13;
    q.z[2] = 1000;
    int o[9] = {0};
    float r[7] = {0};
    printf("%g %g ", f(&p, o, 20), f(&p, &p.a, 20));
    printf("%g ", g(&p, r, 30));
    printf("%g\n", g(&p, v, 30));
    printf("%ld %ld %ld\n", h(&p, &q, 9), h(&p, &q, 10), h(&p, &p, 5));
    printf("%ld %d %d\n", k(&p, 44), p.a, p.b);
}
