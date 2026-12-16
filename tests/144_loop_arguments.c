// A constant mode or callback selects the actual work in the inner loop.
// Keep the generic definitions available to other translation units.
typedef unsigned U;
typedef unsigned long Index;
typedef U (*Term)(U, U);

static U product(U a, U b) { return a * b; }
static U squared(U a, U b) { return (a - b) * (a - b); }

__attribute__((visibility("hidden")))
U evaluate(const U *a, const U *b, Index n, Index sa, Index sb, U h,
           Term term, const U *weights)
{
    if (weights) {
        for (Index i = 0; i < n; ++i)
            h += term(a[i * sa], b[i * sb]) * weights[i];
    } else if (sa == 1 && sb == 1) {
        for (Index i = 0; i < n; ++i)
            h += term(a[i], b[i]);
    } else {
        for (Index i = 0; i < n; ++i)
            h += term(a[i * sa], b[i * sb]);
    }
    return h;
}

U direct(const U *a, const U *b, Index n, U h)
{
    return evaluate(a, b, n, 1, 1, h, product, 0);
}

static inline U apply(const U *a, const U *b, Index n, U h, Term term)
{
    return evaluate(a, b, n, 1, 1, h, term, 0);
}

U forwarded(const U *a, const U *b, Index n, U h)
{
    return apply(a, b, n, h, &squared);
}

U dynamic(const U *a, const U *b, Index n, U h, Term term)
{
    return evaluate(a, b, n, 1, 1, h, term, 0);
}

#ifdef REPLACEABLE
__attribute__((weak))
#endif
U measure(const U *a, const U *b, Index n, U h, U mode)
{
    for (Index i = 0; i < n; ++i) {
        U x = a[i], y = b[i], v;
        switch (mode) {
            case 0: v = x * y; break;
            case 1: v = x - y; break;
            case 2: v = x > y ? x - y : y - x; break;
            case 3: v = x & y; break;
            case 4: v = x | y; break;
            case 5: v = squared(x, y); break;
            default: v = x ^ y; break;
        }
        h += v;
    }
    return h;
}

U selected(const U *a, const U *b, Index n, U h)
{
    return measure(a, b, n, h, 0);
}

__attribute__((visibility("hidden")))
U alternating(const U *a, const U *b, Index n, U h, U mode)
{
    for (Index i = 0; i < n; ++i) {
        if (mode)
            h += product(a[i], b[i]);
        else
            h += squared(a[i], b[i]);
        mode ^= 1;
    }
    return h;
}

U changing(const U *a, const U *b, Index n, U h)
{
    return alternating(a, b, n, h, 1);
}

static volatile U calls;
static U counted(U x, U y) { ++calls; return x * y; }

int main(void)
{
    U a[79], b[79], w[79];
    for (U i = 0; i < 79; ++i) {
        a[i] = i * 877u - 43;
        b[i] = 123456789u * i;
        w[i] = i + 17;
    }
    for (U n = 0; n <= 39; ++n) {
        U dot = 7, dist = 7, mix = 7, weighted = 7, stride = 7;
        for (U i = 0; i < n; ++i) {
            U p = a[i] * b[i];
            U d = a[i] - b[i];
            dot += p;
            dist += d * d;
            mix += i & 1 ? d * d : p;
            weighted += a[i * 2] * b[i] * w[i];
            stride += a[i] * b[i * 2];
        }
        if (direct(a, b, n, 7) != dot || forwarded(a, b, n, 7) != dist) return 1;
        if (selected(a, b, n, 7) != dot || changing(a, b, n, 7) != mix) return 2;
        if (dynamic(a, b, n, 7, squared) != dist) return 3;
        if (evaluate(a, b, n, 2, 1, 7, product, w) != weighted) return 4;
        if (evaluate(a, b, n, 1, 2, 7, product, 0) != stride) return 5;
        calls = 0;
        if (evaluate(a, b, n, 1, 1, 7, counted, 0) != dot || calls != n) return 6;
    }
    return 0;
}
