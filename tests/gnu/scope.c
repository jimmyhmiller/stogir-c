/* Selection/iteration scopes and function-name objects in C99 and later. */
struct tag { char outer; };
static const char *name(int again) {
    static const char *const p = __func__;
    if (again) return __func__;
    if (&__func__[0] != p || p != name(1)) return 0;
    if (!__builtin_types_compatible_p(__typeof__(&__func__[0]), const char *)) return 0;
#ifdef __OPTIMIZE__
    if (!__builtin_constant_p(__func__[0])) return 0;
#endif
    if (__func__[0] != 'n') return 0;
    if (sizeof __func__ != 5 || __builtin_strlen(__func__) != 4) return 0;
    if ((const char *)__func__ == (const char *)"name") return 0;
    return p;
}

int main(void) {
    if (!name(0) || __builtin_strcmp(name(1), "name")) return 1;
    if (sizeof(struct tag { int inner; }) > 1) {
        if (sizeof(struct tag) != sizeof(int)) return 2;
    }
    if (sizeof(struct tag) != 1) return 3;
    while (sizeof(struct tag { long inner; }) == 0) return 4;
    if (sizeof(struct tag) != 1) return 5;
    do { } while (sizeof(struct tag { short inner; }) == 0);
    if (sizeof(struct tag) != 1) return 6;
    switch (sizeof(struct tag { int inner; })) {
    case sizeof(int): break;
    default: return 7;
    }
    if (sizeof(struct tag) != 1) return 8;
    if (1) (void)sizeof(struct tag { double inner; });
    else (void)sizeof(struct tag { short inner; });
    return sizeof(struct tag) != 1;
}
