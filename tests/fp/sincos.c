/* The system entry points have different ABIs. Darwin returns a pair.
   GNU libm writes through two trailing arguments. */
extern double sin(double), cos(double);
extern float sinf(float), cosf(float);

#ifdef LOCAL_PAIR
static void sincos(double x, double *s, double *c) { *s = *c = x; }
static void sincosf(float x, float *s, float *c) { *s = *c = x; }
#endif

__attribute__((noinline)) double two(double x) {
    double s = sin(x), c = cos(x);
    return c - 2*s;
}

__attribute__((noinline)) float two_f(float x) {
    float c = cosf(x), s = sinf(x);
    return 2*c - s;
}

#ifndef PAIRS_ONLY
/* Neither result can be borrowed from a different argument. */
__attribute__((noinline)) double apart(double x, double y) {
    return sin(x) - cos(y);
}

static volatile double input = 0.5;
int main(void) {
    double x = input;
    double a = two(x);
    float b = two_f((float)x);
    double c = apart(x, -2*x);
    if (!(a > -0.081269 && a < -0.081268)) return 1;
    if (!(b > 1.27573f && b < 1.27575f)) return 2;
    if (!(c > -0.060878 && c < -0.060876)) return 3;
    if (two(0) != 1 || two_f(0) != 2) return 4;
    return 0;
}
#endif
