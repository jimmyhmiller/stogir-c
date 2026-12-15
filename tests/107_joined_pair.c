extern int printf(const char *, ...);
#define KEEP static __attribute__((noinline))

typedef struct { unsigned long long value, tag; } Pair;

static Pair *alias;
KEEP void expose(Pair *p) { alias = p; }

KEEP Pair produce(unsigned long long x)
{
    Pair result = {x * 32452843 + 11, (x >> 1) ^ 0xdeadbeef10203040ULL};
    return result;
}

KEEP void mutate(unsigned x)
{
    if (x & 2) alias->value += 17;
    alias->tag ^= alias->value + x;
}

KEEP void copy(Pair *out, unsigned x)
{
    Pair value;
    expose(&value);
    value = produce(x);
    if (value.tag & 1) mutate(x);
    *out = value;
    expose(0);
}

KEEP void partial(Pair *out, unsigned x)
{
    Pair value;
    expose(&value);
    value = produce(x);
    if (x & 1) mutate(x);
    else if (x & 2) value.value = 27 * x;
    *out = value;
    expose(0);
}

int main(void)
{
    Pair x, y;
    unsigned long long sum = 41;
    for (unsigned i = 0; i < 10000; ++i) {
        copy(&x, i);
        partial(&y, i);
        sum = (sum + x.value + 31 * x.tag) * 131 + y.value * 7 + y.tag;
    }
    printf("%llu\n", sum);
}
