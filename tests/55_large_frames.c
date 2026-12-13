#include <stdint.h>
#include <stdio.h>

static int count;
static int update(void) { return ++count; }
static void finish(int (*a)[3]) { count += (*a)[2]; }

static __attribute__((noinline)) int work(int n, int x)
{
    volatile unsigned char bytes[300001];
    unsigned char dynamic[n] __attribute__((aligned(128)));
    bytes[0] = x;
    bytes[300000] = x + 1;
    dynamic[0] = 1;
    dynamic[n - 1] = 5;
    {
        int unused[2][3] = {{update(), 4, 6}, {3, 7, 8}};
        volatile int observed[3] = {update(), 2, x};
    }
    {
        int kept[3] __attribute__((cleanup(finish))) = {x, 3, x + 2};
        int other[6] = {1, 5, update(), x, 6, 7};
        x = other[n % 6];
    }
    return bytes[0] + bytes[300000] + x + dynamic[0] + dynamic[n - 1]
           + ((uintptr_t)dynamic & 127);
}

int main(void)
{
    int a = work(101, 7);
    int b = work(4097, 19);
    printf("%d %d %d\n", a, b, count);
}
