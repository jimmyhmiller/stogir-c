#include <stdio.h>

_Static_assert(__builtin_isinf(__builtin_inf()), "infinity");
_Static_assert(!__builtin_isnormal(0.0), "zero");
_Static_assert(__builtin_isfinite(1.0f), "finite");
_Static_assert(__builtin_isnan(__builtin_nan("")), "quiet NaN");

#define TEST_FP(N, T, COPY)                                              \
    static __attribute__((noinline)) void N(T x, T y)                    \
    {                                                                    \
        printf("%d%d%d%d%d %d%d%d%d%d%d %d\n",                         \
               !!__builtin_signbit(x), !!__builtin_isnan(x),             \
               !!__builtin_isinf(x), !!__builtin_isnormal(x),            \
               !!__builtin_isfinite(x), !!__builtin_isunordered(x, y),   \
               !!__builtin_islessgreater(x, y), !!__builtin_isless(x, y),\
               !!__builtin_islessequal(x, y), !!__builtin_isgreater(x, y),\
               !!__builtin_isgreaterequal(x, y), !!__builtin_signbit(COPY(x, y))); \
    }
TEST_FP(single, float, __builtin_copysignf)
TEST_FP(real, double, __builtin_copysign)
TEST_FP(extended, long double, __builtin_copysignl)

static volatile double samples[] = {
    -0.0, 0.0, 1.0, -2.0, __builtin_inf(), -__builtin_inf(),
    __builtin_nan(""), 0x1p-1074, 0x1p-149
};
static int calls;

static __attribute__((noinline)) double tick(void)
{
    ++calls;
    return 1;
}

int main(void)
{
    for (unsigned i = 0; i < sizeof samples / sizeof *samples; ++i)
        for (unsigned j = 0; j < sizeof samples / sizeof *samples; ++j) {
            single(samples[i], samples[j]);
            real(samples[i], samples[j]);
            extended(samples[i], samples[j]);
        }
    if (__builtin_isunordered(tick(), tick()) || calls != 2)
        return 1;
    if (tick() > __builtin_inf() || -__builtin_inf() > tick() || calls != 4)
        return 2;
    return 0;
}
