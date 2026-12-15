// The same sign-extended word can take part in either a signed or
// an unsigned comparison. Test both orders and force real branches.
extern int printf(const char *, ...);
static volatile unsigned result;

#define CHECK(name, type, condition)                              \
    static __attribute__((noinline)) void name(type x, int y)     \
    {                                                             \
        type b = (type)(long)y;                                   \
        if (condition) result = result * 33 + (unsigned)x + 17;   \
    }

CHECK(eq, long, x == b)
CHECK(ne, long, x != b)
CHECK(lt, long, x < b)
CHECK(le, long, x <= b)
CHECK(gt, long, b < x)
CHECK(ge, long, b <= x)
CHECK(ult, unsigned long, x < b)
CHECK(ule, unsigned long, x <= b)
CHECK(ugt, unsigned long, b < x)
CHECK(uge, unsigned long, b <= x)

int main(void)
{
    static const unsigned long values[] = {
        0, 1, 2, 0x7ffffffe, 0x7fffffff, 0x80000000, 0x80000001, 0xffffffff,
        1UL << 32, 1UL << 63, (1UL << 63) - 1, ~0x80000000UL, ~0x7fffffffUL, ~1UL, ~0UL
    };
    unsigned n = sizeof values / sizeof *values;
    for (unsigned i = 0; i < n; ++i) {
        for (unsigned j = 0; j < n; ++j) {
            unsigned long a = values[i];
            int b = (int)values[j];
            eq((long)a, b);
            ne((long)a, b);
            lt((long)a, b);
            le((long)a, b);
            gt((long)a, b);
            ge((long)a, b);
            ult(a, b);
            ule(a, b);
            ugt(a, b);
            uge(a, b);
        }
    }
    printf("%u\n", result);
}
