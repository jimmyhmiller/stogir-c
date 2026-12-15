#include <stdio.h>
#include <stdint.h>

#define KEEP static __attribute__((noinline))
typedef struct { double x, y, z; } point;

KEEP double triangle(int focus)
{
    point a[] = {{2, 3, -1}, {4, -7, 11}, {13, 17, 19}, {23, 29, 31}, {37, 41, 43}, {-3, 7, -9}};
    for (int i = 0; i < 6; i++) {
        point *p = &a[i];
        for (int j = i + 1; j < 6; j++) {
            point *q = &a[j];
            double d = p->x - q->x;
            p->y += q->z * d;
            q->z -= p->x + p->z;
        }
    }
    return a[focus].x + a[focus].y + a[focus].z;
}

KEEP int sparse(int i)
{
    int a[96] = {1, 2, 3, [55] = 31, [66] = -3, [95] = 72};
    int s = 0;
    for (int j = 0; j < 96; j++) s += (i + j) * a[j];
    return s;
}

KEEP unsigned narrow(unsigned v)
{
    unsigned char i;
    for (i = 1; i < 13; i++) {
        if (v & 1) v = (v >> 1) ^ 0x80200003u;
        else v >>= 1;
    }
    return i ^ v;
}

KEEP int mutate(int n)
{
    int x = 0, i;
    for (i = 1; i < 14; i++) {
        if (i == n) ++i;
        x = 3 * x + i;
    }
    return i * 151 + x;
}

KEEP int address(int n)
{
    int s = 0, i;
    int *p = &i;
    for (i = 0; i < 10; i++) {
        if (i == n) *p += 2;
        s += i * 2;
    }
    return s + i;
}

KEEP int skipped(int n)
{
    int s = 0;
    volatile unsigned char i;
    for (i = 0; i < 8; i++) {
        if (i == n) continue;
        if (i + n == 10) break;
        s += i;
    }
    return s * 11 + i;
}

KEEP unsigned conversion(unsigned n)
{
    unsigned i, s = n;
    for (i = 0; (_Bool)i < 1; i++) s ^= i + 11;
    for (i = (unsigned char)258; i < 7; i++) s += i;
    for (i = 0; i < (unsigned char)259; i++) s = 137 * s + i;
    return i + s;
}

KEEP unsigned feedback(unsigned x, unsigned data)
{
    for (unsigned char i = 0; i < 8; i++) {
        unsigned v = (x ^ (data >> (i + 4))) & 1;
        x >>= 1;
        if (v) x ^= 0xA001;
    }
    return x;
}

int main(void)
{
    for (int n = 0; n < 6; ++n) printf("%.0f %d\n", triangle(n), sparse(n));
    for (int n = 0; n < 16; ++n)
        printf("%u %d %d %d %u\n", narrow(0xbeef0021u * n), mutate(n),
               address(n), skipped(n), conversion(n));
    unsigned s = 0;
    for (unsigned i = 0; i < 65536; ++i)
        s = s * 1664525u + feedback((i * 23u) ^ 0xF1241234u, i * 43031u);
    printf("%u\n", s);
}
