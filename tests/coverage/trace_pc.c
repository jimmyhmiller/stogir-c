// The hook and the observer must never recursively enter the hook.
#include <stdarg.h>

#if !__has_attribute(__no_sanitize_coverage__)
#error cannot exclude a function from coverage
#endif

static volatile unsigned hits;

__attribute__((__no_sanitize_coverage__))
void __sanitizer_cov_trace_pc(void)
{
    ++hits;
}

__attribute__((noinline, no_sanitize("coverage")))
static int quiet(int n)
{
    return n ? n + 1 : 3;
}

__attribute__((noinline))
static double sum(int n, ...)
{
    va_list ap;
    va_start(ap, n);
    double result = 0;
    for (int i = 0; i < n; i++) {
        double value = va_arg(ap, double);
        if (value > 0) result += value;
    }
    va_end(ap);
    return result;
}

__attribute__((no_sanitize_coverage))
int main(void)
{
    if (quiet(12) != 13 || hits) return 1;
    if (sum(4, 1.5, -2.0, 4.25, 9.0) != 14.75) return 2;
#ifdef DISABLED
    return hits != 0;
#else
    return hits < 5;
#endif
}
