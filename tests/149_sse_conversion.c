// CVTSS2SI follows MXCSR. CVTTSS2SI always truncates. Neither behaves
// like a saturating conversion on invalid input.
#include <stdio.h>
#if defined(__x86_64__) && defined(__SSE__)
#include <xmmintrin.h>
#include <limits.h>
#include <math.h>

#if !__has_builtin(__builtin_ia32_cvtss2si) || !__has_builtin(__builtin_ia32_cvttss2si)
#error Missing x86 scalar SSE conversions
#endif

static __attribute__((noinline)) long rounded(__m128 v)
{
    return _mm_cvtss_si32(v);
}

static __attribute__((noinline)) long chopped(float f)
{
    return _mm_cvtt_ss2si(_mm_set_ss(f));
}

static int check(void)
{
    static const struct {
        float x;
        int nearest, down, up, zero;
    } inputs[] = {
        { 0.5f, 0, 0, 1, 0 }, { -0.5f, 0, -1, 0, 0 },
        { 1.5f, 2, 1, 2, 1 }, { -1.5f, -2, -2, -1, -1 },
        { 2.5f, 2, 2, 3, 2 }, { -2.5f, -2, -3, -2, -2 },
        { 0x1.fffffep30f, 2147483520, 2147483520, 2147483520, 2147483520 },
        { 0x1p31f, INT_MIN, INT_MIN, INT_MIN, INT_MIN },
        { -0x1p31f, INT_MIN, INT_MIN, INT_MIN, INT_MIN },
        { -0x1.000002p31f, INT_MIN, INT_MIN, INT_MIN, INT_MIN },
        { INFINITY, INT_MIN, INT_MIN, INT_MIN, INT_MIN },
        { -INFINITY, INT_MIN, INT_MIN, INT_MIN, INT_MIN },
        { NAN, INT_MIN, INT_MIN, INT_MIN, INT_MIN }
    };
    static const unsigned modes[] = {
        _MM_ROUND_NEAREST, _MM_ROUND_DOWN, _MM_ROUND_UP, _MM_ROUND_TOWARD_ZERO
    };
    for (unsigned m = 0; m < sizeof modes / sizeof modes[0]; ++m) {
        _MM_SET_ROUNDING_MODE(modes[m]);
        for (unsigned i = 0; i < sizeof inputs / sizeof inputs[0]; ++i) {
            volatile float x = inputs[i].x;
            int want = m == 0 ? inputs[i].nearest : m == 1 ? inputs[i].down :
                       m == 2 ? inputs[i].up : inputs[i].zero;
            __m128 v = _mm_setr_ps(x, -20, NAN, INFINITY);
            if (rounded(v) != want || chopped(x) != inputs[i].zero) return 1;
            if (_mm_cvt_ss2si(_mm_set_ss(x)) != want) return 2;
            if (_mm_cvttss_si32(v) != inputs[i].zero) return 3;
        }
    }
    volatile __m128 v[2] = { { -2.75f, 1, 2, 3 }, { 4.5f, 4, 5, 6 } };
    int i = 0;
    if (__builtin_ia32_cvtss2si(v[i++]) != -2 || i != 1) return 4;
    if (__builtin_ia32_cvttss2si(v[i++]) != 4 || i != 2) return 5;
    return 0;
}
#endif

int main(void)
{
#if defined(__x86_64__) && defined(__SSE__)
    unsigned saved = _mm_getcsr();
    int error = check();
    _mm_setcsr(saved);
    if (error) return error;
#elif defined(__aarch64__) && (__has_builtin(__builtin_ia32_cvtss2si) || __has_builtin(__builtin_ia32_cvttss2si))
#error SSE builtin should be target-specific
#endif
    puts("ok");
    return 0;
}
