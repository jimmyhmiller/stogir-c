// Resolving a function pointer can bring an address-taken local into
// a caller whose direct callees would not need a strong stack guard.
typedef unsigned U;
typedef U (*Term)(U, U);

static __attribute__((noinline)) void adjust(U *n) { *n += 3; }

static U product(U a, U b)
{
    U n = a * b;
    adjust(&n);
    return n;
}

static U fold(const U *a, U n, Term term)
{
    U h = 0;
    for (U i = 0; i < n; ++i)
        h += term(a[i], a[i]);
    return h;
}

U passed(const U *a, U n) { return fold(a, n, product); }

U saved(U a, U b)
{
    Term f = &product;
    return f(a, b);
}

int main(void)
{
    const U a[] = {5, 8, 2};
    return passed(a, 3) != 102 || saved(7, 9) != 66;
}
