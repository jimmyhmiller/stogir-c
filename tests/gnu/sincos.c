#if !__has_builtin(__builtin_sincos) || !__has_builtin(__builtin_sincosf) || !__has_builtin(__builtin_sincosl)
#error missing sincos builtin
#endif

static volatile long double input = 0.5L;
#define CHECK(T, fn) do {                                     \
    T s = 0, c = 0;                                          \
    fn(input, &s, &c);                                       \
    if (!(s > .479 && s < .480 && c > .877 && c < .878))    \
        return __LINE__;                                     \
} while (0)

int main(void)
{
    CHECK(double, __builtin_sincos);
    CHECK(float, __builtin_sincosf);
    CHECK(long double, __builtin_sincosl);
    double s, c;
    __builtin_sincos(0.0, &s, &c);
    return s != 0 || c != 1;
}
