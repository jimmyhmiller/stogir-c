/* Append to an empty suffix or a nonempty string. The return value
   is the original pointer and each argument is evaluated once. */
extern char *strcat(char *, const char *);
extern int strcmp(const char *, const char *);

static unsigned visits;

__attribute__((noinline)) static char *next(char *p) {
    ++visits;
    return p;
}

__attribute__((noinline)) static char *append(char *dst) {
    return strcat(next(dst), "xyz\0abc");
}

__attribute__((noinline)) static char *fortified(char *dst) {
    return __builtin___strcat_chk(next(dst), "!", (__SIZE_TYPE__)-1);
}

int main(void) {
    /* The zero preceding an ordinary string cannot end it. */
    char buf[32] = {0, 'a', 'b', 0, '?', '?', '?', '#', '#', '#'};
    char *p = &buf[1];
    if (append(p) != p || strcmp(p, "abxyz") || buf[7] != '#') return 1;
    if (fortified(p + 5) != p+5 || strcmp(p, "abxyz!") || buf[8] != '#') return 2;
    if (fortified(p) != p || strcmp(p, "abxyz!!") || buf[9] != '#') return 3;
    if (__builtin_strcat(next(p), "") != p || strcmp(p, "abxyz!!")) return 4;
    if (visits != 4) return 5;
    p[0] = 0;
    for (unsigned i = 0; i < 9; ++i) {
        if (append(p + 3*i) != p + 3*i) return 6;
    }
    if (visits != 13 || strcmp(p, "xyzxyzxyzxyzxyzxyzxyzxyzxyz")) return 7;
    if (__builtin___strcat_chk(p, "!", sizeof(buf)-1) != p || p[27] != '!' || p[28]) return 8;
    return 0;
}
