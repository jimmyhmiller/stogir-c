#include <stdio.h>

static int classify(long long x) {
    switch (x) {
    case -1000000 ... -4: return -1;
    case -3: return 10;
    case 7 ... 3000: return 20;
    case 0xfffffffeLL ... 0x100000900LL: return 30;
    case 0x100000905LL: return 40;
    default: return 0;
    }
}

static int high(unsigned long long x) {
    switch (x) {
    case 0xffffffffffff0000ULL ... 0xffffffffffffffffULL: return 1;
    default: return 2;
    }
}

int main(void) {
    long long xs[] = { -1000001, -1000000, -500000, -4, -3, -2, 6, 7, 8,
                       3000, 3001, 0xfffffffdLL, 0xfffffffeLL, 0x100000000LL,
                       0x100000900LL, 0x100000901LL, 0x100000905LL };
    for (int i = 0; i < (int)(sizeof(xs)/sizeof(xs[0])); i++)
        printf("%d %d\n", classify(xs[i]), high(xs[i]));
    switch (-900) {
    case -2000 ... 0: puts("in"); break;
    default: puts("out"); break;
    }
    return 0;
}
