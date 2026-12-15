/* Also compiled freestanding for the AArch64 vectorization checks. */
extern int printf(const char *, ...);

/* The differences feed both a scalar calculation and two pairs of
   updates. Each pair in turn drives the positions on the next trip.
   The inputs and all the intermediate results are exactly dyadic. */
static __attribute__((noinline)) double
steps(double x, double y, double u, double v, double a, double b,
      double dt, unsigned count)
{
    double vx = 1, vy = -3, vu = 4, vv = 0;
    double total = 0;
    for (unsigned i = 0; i < count; ++i) {
        double dx = x - u, dy = y - v;
        total += dx * dx * a + dy * dy * b;
        vx -= dx * b * dt;
        vy -= dy * b * dt;
        vu += dx * a * dt;
        vv += dy * a * dt;
        x += dt * vx;
        y += dt * vy;
        u += dt * vu;
        v += dt * vv;
    }
    return total + vx + 2 * vy + 3 * vu + 4 * vv + x - y + 5 * u - 7 * v;
}

int main(void)
{
    for (unsigned i = 0; i <= 7; ++i) {
        printf("%.12f %.12f\n", steps(-5, 2, 1, 0, 1, 3, .5, i),
               steps(2, 9, 7, -2, 4, 9, .25, i));
    }
}
