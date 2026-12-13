/* Reserve these even in functions that never read the variables. Restore
   their entry values before returning to a caller built with the normal ABI. */
#ifdef __x86_64__
register unsigned long cursor asm("rbx");
register unsigned long count asm("r14");
#else
register unsigned long cursor asm("esi");
register unsigned long count asm("edi");
#endif

static __attribute__((noinline)) unsigned work(unsigned n, unsigned a, unsigned b,
                                               unsigned c, unsigned d, unsigned e)
{
    volatile unsigned table[n];
    for (unsigned i = 0; i < n; i++)
        table[i] = (i * a + b) ^ (i * c - d);
    for (unsigned i = 0; i < n; i++)
        e += table[i];
    return e;
}

static __attribute__((noinline)) void accumulate(unsigned n)
{
    cursor += work(n, 7, 8, 3, 1, 5);
    count++;
}

static __attribute__((noinline)) int scratch(unsigned v)
{
    struct record { unsigned value[8]; } a = {{v, 5}}, b;
    unsigned x = 19, expected = 19;
    if (!__atomic_compare_exchange_n(&x, &expected, 32, 0, 5, 5))
        return 0;
    if (__atomic_fetch_add(&x, 2, 5) != 32)
        return 0;
    b = a;
    volatile unsigned long long dividend = 100000000001ULL;
    return x == 34 && b.value[0] == v && b.value[1] == 5 &&
           b.value[7] == 0 && dividend / v == 33333333333ULL;
}

static int transfer(void)
{
    __label__ finish;
    __attribute__((noinline)) void jump(unsigned n) {
        count = n;
        goto finish;
    }
    jump(29);
    return 0;
finish:
    return count == 29;
}

int main(void)
{
    unsigned long original = cursor;
    unsigned long original_count = count;
    cursor = 10;
    count = ~0ul;
    accumulate(113);
    unsigned expected = 15;
    for (unsigned i = 0; i < 113; i++)
        expected += (i * 7 + 8) ^ (i * 3 - 1);
    int ok = scratch(3) && cursor == expected && count == 0 && transfer();
    asm volatile ("add $2,%0" : "+r"(count));
    ok &= count == 31 && cursor == expected;
    count = original_count;
    cursor = original;
    return !ok;
}
