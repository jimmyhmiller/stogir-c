/* Instrumentation must preserve return values and follow lexical exits. */
#define skip __attribute__((no_instrument_function))
#define separate __attribute__((noinline))

static unsigned calls, exits, bad, active;
static void *functions[8], *parents[8];

skip void __cyg_profile_func_enter(void *fn, void *caller)
{
    if (!fn || !caller || active >= 8) __builtin_trap();
    functions[active] = fn;
    parents[active++] = caller;
    calls++;
}

skip void __cyg_profile_func_exit(void *fn, void *caller)
{
    if (!active) __builtin_trap();
    --active;
    if (functions[active] != fn || parents[active] != caller) bad++;
    exits++;
}

static skip void cleanup(int *v)
{
    if (active != 1 || *v != 11) bad++;
}

static separate double inner(int n)
{
    if (active != 2 || functions[1] != (void *)inner) bad++;
    return n + 0.5;
}

static separate double outer(int n)
{
    int count __attribute__((cleanup(cleanup))) = 11;
    if (active != 1 || functions[0] != (void *)outer) bad++;
    while (n > 0) {
        int a[n];
        a[0] = count;
        if (a[0] == 11) goto done;
        --n;
    }
    return 0.0;
done:
    return inner(n) + count;
}

static separate void empty(void) {}

int main(void) skip;
int main(void)
{
    if (calls || exits) return 1;
    if (outer(6) != 17.5 || calls != 2 || exits != 2 || bad) return 2;
    if (outer(0) != 0 || calls != 3 || exits != 3 || bad) return 3;
    empty();
    return calls != 4 || exits != 4 || bad || active;
}
