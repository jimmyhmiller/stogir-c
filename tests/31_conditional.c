#include <stdio.h>

#define RETRY(n) ({ __label__ again; int v; again: v = ++(n); if (v == 1) goto again; v; })

static int calls;
static int next_value(void) { return ++calls; }

int main(void) {
    int i = 0, j = 0;
    int first = i++ ?: ++j;
    int second = i++ ?: ++j;
    int n = 0;
    int a = RETRY(n) ?: RETRY(n);
    int b = next_value() ?: next_value();
    int data[] = {17, 29};
    int *ptr = data;
    int x = *(ptr++ ?: data);
    double y = -0.25;
    double z = y++ ?: 4;
    int count = 0;
    for (;;) {
        int result = ({ if (count == 2) break; ++count; }) ?: 5;
        if (result != count) return 1;
    }
    printf("%d %d %d %d %d %d %d %d %d %td %.2f %.2f %d\n",
           first, second, i, j, a, n, b, calls, x, ptr - data, z, y, count);
    return 0;
}
