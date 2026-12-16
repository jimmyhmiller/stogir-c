// Invariant dispatch, ordinary fallthrough, loop header effects and
// side exits. Accumulate modulo 2^32 with every possible scalar tail.
typedef unsigned U;
typedef unsigned long N;

U choices(const U *a, const U *b, N n, U h, U mode)
{
    for (N i = 0; i < n; ++i) {
        U x = a[i], y = b[i], v;
        switch (mode & 7) {
            case 0: v = x * y; break;
            case 1: v = x + y; break;
            case 2: v = x | y; break;
            default: v = x ^ y; break;
            case 3: v = x & y; break;
            case 4: v = x - y; break;
            case 5:
            case 6: v = (x - y) * (x - y); break;
        }
        h += v;
    }
    return h;
}

U binary(const U *a, const U *b, N n, U h, int mode)
{
    for (N i = 0; i < n; ++i) {
        if (mode < 0) h += a[i] * b[i];
        else h += a[i] ^ b[i];
    }
    return h;
}

U ternary(const U *a, const U *b, N n, U h, int mode)
{
    for (N i = 0; i < n; ++i)
        h += mode < 0 ? a[i] * b[i] : a[i] ^ b[i];
    return h;
}

U converted(U *out, U n, int mode)
{
    U j = 0;
    for (U i = 0; i < n; ++i)
        out[j++] = mode ? -(int)(i & 255) : i + 12u;
    return j;
}

static volatile U tests, starts, updates;
U missing(U n, int mode)
{
    U h = 3;
    for (U i = starts++; (++tests, i < n); ++i, ++updates) {
        h *= 7;
        switch (mode) {
            case -1: h += i; break;
            case 0: h ^= i; break;
        }
        h += 9;
    }
    return h;
}

U repeated(const U *a, U n, U flag)
{
    U h = 5, i = 0;
    while (i < n) {
        if (!flag) h += a[i];
        ++i;
    }
    if (!n) return h;
    do {
        --i;
        if (flag) h ^= a[i];
        else h -= 1;
    } while (i);
    return h;
}

U fallthrough(const U *a, const U *b, N n, int mode)
{
    U h = 0;
    for (N i = 0; i < n; ++i) {
        switch (mode) {
            case 0: h += a[i] * b[i]; /* fall through */
            case 1: h += b[i]; break;
            default: h += a[i];
        }
    }
    return h;
}

U moving(const U *a, const U *b, N n, U mode)
{
    U h = 0;
    for (N i = 0; i < n; ++i) {
        switch (mode) {
            case 0: h += a[i] * b[i]; break;
            default: h += a[i]; break;
        }
        mode ^= 1;
    }
    return h;
}

U observed(const U *a, const U *b, N n, volatile U mode)
{
    U h = 0;
    for (N i = 0; i < n; ++i) {
        if (mode) h += a[i] * b[i];
        else h += b[i];
    }
    return h;
}

int main(void)
{
    U a[71], b[71], out[72];
    for (U i = 0; i < 71; ++i) {
        a[i] = 0xff112233u * i - 1;
        b[i] = i * 1177u + 31;
    }
    for (U n = 0; n <= 71; ++n) {
        for (int k = -3; k <= 10; ++k) {
            U mode = (U)k & 7;
            U h = 11, bin = 17, miss = 3, rep = 5, fall = 0, move = 0, obs = 0;
            for (U i = 0; i < n; ++i) {
                U x = a[i], y = b[i];
                h += mode == 0 ? x * y : mode == 1 ? x + y : mode == 2 ? x | y :
                     mode == 3 ? x & y : mode == 4 ? x - y : mode == 7 ? x ^ y : (x - y) * (x - y);
                bin += k < 0 ? x * y : x ^ y;
                miss *= 7;
                if (k == -1) miss += i;
                if (k == 0) miss ^= i;
                miss += 9;
                if (k) rep ^= x;
                else rep += x - 1;
                fall += k == 0 ? x * y + y : k == 1 ? y : x;
                move += ((U)k ^ (i & 1)) ? x : x * y;
                obs += k ? x * y : y;
            }
            if (choices(a, b, n, 11, k) != h || binary(a, b, n, 17, k) != bin) return 1;
            starts = tests = updates = 0;
            if (missing(n, k) != miss || starts != 1 || tests != n + 1 || updates != n) return 2;
            if (repeated(a, n, k) != rep || fallthrough(a, b, n, k) != fall) return 3;
            if (moving(a, b, n, k) != move || observed(a, b, n, k) != obs) return 4;
            if (ternary(a, b, n, 17, k) != bin) return 5;
            out[n] = 123;
            if (converted(out, n, k) != n || out[n] != 123) return 6;
            for (U i = 0; i < n; ++i)
                if (out[i] != (k ? 0u - i : i + 12)) return 7;
        }
    }
    return 0;
}
