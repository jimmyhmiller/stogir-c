// Select the difference using the comparison before subtracting.
// Neither the wrapped subtraction nor its sign determines the answer.
typedef unsigned U;
typedef unsigned long N;

U distance(const U *a, const U *b, N n, U h)
{
    for (N i = 0; i < n; ++i)
        h += a[i] > b[i] ? a[i] - b[i] : b[i] - a[i];
    return h;
}

U signed_distance(const int *a, const int *b, N n, U h)
{
    for (N i = 0; i < n; ++i) {
        int x = a[i], y = b[i];
        h += x > y ? (U)x - (U)y : (U)y - (U)x;
    }
    return h;
}

#define REDUCE(name, T, expr) \
    U name(const T *a, const T *b, N n, U h) \
    { \
        for (N i = 0; i < n; ++i) { \
            T x = a[i], y = b[i]; \
            h += (expr); \
        } \
        return h; \
    }

REDUCE(largest, U, x < y ? y : x)
REDUCE(least, int, x < y ? x : y)
REDUCE(filtered, U, x <= y ? x + 3 : 0)
REDUCE(different, U, x != y ? x ^ 15 : y)
REDUCE(equal, U, x == y ? x - 15 : y)
REDUCE(limit, U, x < 4 ? x : y)
REDUCE(reversed, U, x > y ? y - x : x - y)
REDUCE(mixed, int, (long long)x < (long long)(U)y ? x : y)

int main(void)
{
    static const int edge[] = {-2147483647 - 1, -2147483647, -1, 0, 1, 3, 4, 2147483647};
    U a[65], b[65];
    int c[65], d[65];
    for (U i = 0; i < 65; ++i) {
        a[i] = c[i] = edge[(i / 8) & 7];
        b[i] = d[i] = edge[i & 7];
    }
    for (N n = 0; n <= 65; ++n) {
        U dist = 0, sd = 0, mx = 0, mn = 0, filt = 0;
        U ne = 0, eq = 0, small = 0, mixed_sum = 0;
        for (N i = 0; i < n; ++i) {
            long long diff = (long long)a[i] - b[i];
            long long signed_diff = (long long)c[i] - d[i];
            dist += (U)(diff < 0 ? -diff : diff);
            sd += (U)(signed_diff < 0 ? -signed_diff : signed_diff);
            mx += diff >= 0 ? a[i] : b[i];
            mn += signed_diff <= 0 ? c[i] : d[i];
            if (diff <= 0) filt += a[i] + 3;
            ne += diff ? a[i] ^ 15 : b[i];
            eq += diff ? b[i] : a[i] - 15;
            small += a[i] <= 3 ? a[i] : b[i];
            mixed_sum += c[i] < 0 || a[i] < b[i] ? a[i] : b[i];
        }
        if (distance(a, b, n, 37) != dist + 37) return 1;
        if (signed_distance(c, d, n, 37) != sd + 37) return 2;
        if (largest(a, b, n, 37) != mx + 37 || least(c, d, n, 37) != mn + 37) return 3;
        if (filtered(a, b, n, 37) != filt + 37 || different(a, b, n, 37) != ne + 37) return 4;
        if (equal(a, b, n, 37) != eq + 37 || limit(a, b, n, 37) != small + 37) return 5;
        if (reversed(a, b, n, 37) != 37 - dist || mixed(c, d, n, 37) != 37 + mixed_sum) return 6;
    }
    return 0;
}
