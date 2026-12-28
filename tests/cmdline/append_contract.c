#if defined(OTHER)
extern long strcat(long, const char *);
long join(long p) { return strcat(p, "x"); }
#elif defined(CHECKED)
char *join(char *p) { return __builtin___strcat_chk(p, "x", 24); }
#else
extern char *strcat(char *, const char *)
#if defined(RENAME)
    __asm__("my_append")
#elif defined(WEAK)
    __attribute__((weak))
#endif
    ;
char *join(char *p) { return strcat(p, "x"); }
#endif
