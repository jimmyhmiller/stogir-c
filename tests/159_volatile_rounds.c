// A local array is read each time round a loop and written there through a
// pointer to volatile, after the function that writes it was put in place.
extern int printf(const char *, ...);

static void scale(volatile double *x, double y) { x[0] = x[0] * y; x[1] = x[1] + y; }

__attribute__((noinline)) static int exponent(double r)
{
    double rr[2];
    int e = 0;
    rr[0] = r;
    rr[1] = 0.0;
    if (rr[0] > 1e3) {
        while (rr[0] > 1e3 && e < 100) { e++; scale(rr, 0.5); }
    } else {
        while (rr[0] < 1e1 && e > -100) { e--; scale(rr, 2.0); }
    }
    return e * 1000 + (int)rr[0] + (int)rr[1];
}

__attribute__((noinline)) static unsigned countdown(unsigned n)
{
    unsigned left[1] = {n}, rounds = 0;
    volatile unsigned *p = left;
    while (left[0] && rounds < 1000) { *p = left[0] >> 1; rounds++; }
    return rounds;
}

int main(void)
{
    printf("%d %d %d\n", exponent(123456.0), exponent(0.001), exponent(50.0));
    printf("%u %u %u\n", countdown(0), countdown(1), countdown(0x80000000u));
    return 0;
}
