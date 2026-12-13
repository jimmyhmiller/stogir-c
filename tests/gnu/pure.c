/* Pure calls may observe memory. Only unused results can be dropped, and
   every argument must still be evaluated exactly once. */
extern int absent(int) __attribute__((__pure__));
__attribute__((const)) extern int unused(int);
static int *escaped;
static volatile int count;

static __attribute__((pure, noinline)) int observed(int n) {
    return *escaped + n;
}

static __attribute__((noinline)) int changed(int n) {
    *escaped = 7;
    return n;
}

int main(void) {
    int a[3];
    escaped = &a[1];
    absent(++count);
    (void)unused(++count);
    if (count != 2) return 1;
    a[1] = 0;
    int x = observed(5);
    if (a[1] || x != 5) return 2;
    a[1] = 0;
    x = changed(2);
    if (!a[1] || x != 2) return 3;
    if (observed(5) != 12) return 4;
    a[1] = 0;
    x = observed(changed(4));
    if (!a[1] || x != 11) return 5;
    return 0;
}
