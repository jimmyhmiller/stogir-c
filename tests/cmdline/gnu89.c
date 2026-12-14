#if !defined(__GNUC_GNU_INLINE__) || defined(__GNUC_STDC_INLINE__)
#error expected GNU inline semantics
#endif
#ifdef LEGACY
#ifdef __STDC_VERSION__
#error unexpected C99 version in GNU89 mode
#endif
struct record { char bytes[17]; };
extern struct record object, make_record(void);
/* Only the lvalue array decays in the right operand of a C90 comma. */
typedef char check_lvalue[sizeof(0, object.bytes) == sizeof(char *) ? 1 : -1];
typedef char check_rvalue[sizeof(0, make_record().bytes) == 17 ? 1 : -1];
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
