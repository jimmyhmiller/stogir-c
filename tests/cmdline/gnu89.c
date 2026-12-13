#if !defined(__GNUC_GNU_INLINE__) || defined(__GNUC_STDC_INLINE__)
#error expected GNU inline semantics
#endif
#ifdef LEGACY
#ifdef __STDC_VERSION__
#error unexpected C99 version in GNU89 mode
#endif
#endif

/* GNU inline supplies an external definition, even for an address-taken
   function referenced by a translation unit with no other definition. */
__inline__ int twice(int x) { return x + x; }
int (*volatile call_twice)(int) = twice;

int main(void)
{
    return call_twice(later(3.5f, (short)4)) != 14;
}

int later(double a, int b) { return (int)a + b; }
