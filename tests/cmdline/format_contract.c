#if defined(OTHER)
extern long sprintf(long, const char *, ...);
long test(long p, int v) { return sprintf(p, "%d", v); }
#elif defined(SMALL)
int test(char *p, int v) { return __builtin___sprintf_chk(p, 0, 11, "%d", v); }
#elif defined(SIDE_EFFECT)
int test(char *p, int v, unsigned long *n) { return __builtin___sprintf_chk(p, 0, (*n)++, "%d", v); }
#else
extern int sprintf(char *, const char *, ...)
#if defined(RENAME)
    __asm__("other_format")
#elif defined(WEAK)
    __attribute__((weak))
#endif
    ;
int test(char *p, int v, const char *fmt) {
#if defined(VARIABLE)
    return sprintf(p, fmt, v);
#elif defined(PAD)
    return sprintf(p, "%03d", v);
#elif defined(MORE)
    return sprintf(p, "%d", v, p[0]++);
#elif defined(LONG)
    return sprintf(p, "%ld", (long)v);
#else
    return sprintf(p, "%d", v);
#endif
}
#endif
