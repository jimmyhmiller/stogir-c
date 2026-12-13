/* x86 GNU decimal floating point. Exercise the two BID layouts as well
   as arithmetic, cdecl and SysV arguments and results. */
_Static_assert(sizeof(_Decimal32) == 4 && sizeof(_Decimal64) == 8, "size");
struct amounts { _Decimal32 low; _Decimal64 high; };
_Static_assert(sizeof(struct amounts) == 16 && _Alignof(struct amounts) == 8, "record ABI");
_Static_assert(!__builtin_types_compatible_p(_Decimal64, double), "distinct");
_Static_assert((int)(1.20DD / 0.03DD) == 40, "constant division");
_Static_assert(0.1df + 0.2df == 0.3df, "decimal addition");
_Static_assert(1.0000005DF == 1.000000DF, "ties round down to even");
_Static_assert(1.0000015DF == 1.000002DF, "ties round up to even");

static volatile _Decimal32 tiny = 1e-101DF;
static volatile _Decimal64 least = 1e-398DD;
static volatile _Decimal64 zero = -0.00DD;
static volatile _Decimal32 large = 9999999.0DF;
static volatile _Decimal64 wide = 9999999999999999.0DD;
static volatile unsigned long long integer = 1234567890123456ULL;
static volatile double binary = 0.125;

__attribute__((noinline))
static _Decimal64 combine(_Decimal32 a, _Decimal64 b, int count) {
    return (a + b) * count / 2;
}

int main(void) {
    if (zero || zero != 0.DD || zero != -0.0DD || (_Bool)zero) return 1;
    if (!least || !tiny || least < 0.DD || tiny <= 0.DF) return 2;
    if (wide != 9999999999999999.DD || large != 9999999.DF) return 3;
    if (combine(0.1DF, 0.2DD, 6) != 0.9DD) return 4;
    if ((_Decimal64)integer != 1234567890123456.DD) return 5;
    if ((unsigned long long)wide != 9999999999999999ULL) return 6;
    volatile _Decimal32 a = (_Decimal32)binary;
    if (a != 0.125DF || (double)a != binary || (long double)a != 0.125L) return 7;
    a += 0.625DF;
    if (a++ != 0.75DF || a != 1.75DF || --a != 0.75DF) return 8;
    volatile _Decimal64 b = -a;
    if (-b != a || b >= 0.DD || b > a || (int)(b - 1.DD) != -1) return 9;
    if ((float)(_Decimal32)b != -0.75f) return 10;
    return 0;
}
