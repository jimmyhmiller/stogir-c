typedef unsigned U;

U run(U *a, U *b, U pick);

#ifndef DRIVER
U run(U *a, U *b, U pick) {
#ifdef DIRECT
    U *h = a;
#else
    U *h = pick ? a : b;
#endif
    U sum = 0;
    while (h[0]) {
        U n = h[0];
        sum = sum * 33 + h[1];
        h[1] = h[n];
        h[n] = ~0u;  /* Sentinel for an unpaired child. */
        --h[0];
        U i = 1;
        while (2 * i <= h[0]) {
            U j = 2 * i;
            if (h[j] > h[j + 1]) ++j;
            if (h[i] < h[j]) break;
            U old = h[i];
            h[i] = h[j];
            h[j] = old;
            i = j;
        }
    }
    return sum;
}
#else
#include <stdio.h>
#include <string.h>
int main(void) {
    U model[128], heap[128], hash = 0;
    model[0] = 127;
    for (U i = 1; i < 128; ++i) model[i] = 1024 * i + (i * 73) % 1024;
    for (U round = 0; round < 16384; ++round) {
        memcpy(heap, model, sizeof heap);
        /* Both variants drain the same heap through a separate call. */
        hash = hash * 31 + run(heap, heap, round & 1);
    }
    printf("%u\n", hash);
}
#endif
