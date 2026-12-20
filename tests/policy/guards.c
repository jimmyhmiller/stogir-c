#include <stdio.h>
#include <stdlib.h>
typedef unsigned long word;
static volatile word effects;
static volatile word read_count;
static word next(word n) {
    read_count++;
    return n;
}
static word adjust(word x, word mode) {
    effects++;
    return mode ? (x * 19 + mode) ^ 71 : x + 17;
}
__attribute__((noinline)) static word dispatch(word x, word mode) {
    return adjust(next(x), next(mode)) ^ 83;
}
typedef struct { word x, y; } pair;
typedef pair (*step)(word, word);
static pair advance(word x, word y) { effects++; return (pair){x + y, x - y}; }
static pair undo(word x, word y) { effects++; return (pair){x - y, x + y}; }
static step volatile steps[] = {advance, undo};

__attribute__((noinline)) static word fold(step fn, word x, word y) {
    pair r = fn(next(x), next(y));
    return r.x * 43 + r.y;
}

int main(void) {
    word sum = 0;
    for (word i = 0; i < 20000; i++) {
        sum += dispatch(i, i & 1);
        sum += fold(steps[(i / 2) & 1], i, sum);
    }
    if (effects != 40000 || read_count != 80000) abort();
    printf("%lu\n", sum);
}
