#if !__has_builtin(__builtin_prefetch)
#error prefetch support missing
#endif

__attribute__((noinline)) unsigned hints(unsigned char *p)
{
    unsigned i = 0;
    __builtin_prefetch(&p[i++]);
    __builtin_prefetch(&p[i++], 0, 0);
    __builtin_prefetch(&p[i++], 0, 1);
    __builtin_prefetch(&p[i++], 0, 2);
    __builtin_prefetch(&p[i++], 1, 0);
    __builtin_prefetch(&p[i++], 1, 1);
    __builtin_prefetch(&p[i++], 1, 2);
    __builtin_prefetch(&p[i++], 1);
    return i;
}

int main(void)
{
    unsigned char a[8];
    return hints(a) != 8;
}
