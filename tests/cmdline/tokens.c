/* Phase 3 token boundaries depend on the selected language version. */
#define Q_(x) #x
#define Q(x) Q_(x)
#define join(a,b) a %:%: b
#define exp_digit 7
#define EMPTY
#define NOTHING() EMPTY EMPTY
#define ID(x) x
#define END(x) x EMPTY
#define AROUND(x) + x+
#define TWICE(x) x+x
#ifndef __STDC_VERSION__
/* In strict C90 this is division with an intervening block comment. */
int divided = 12 //**/ 3
;
#endif
int main(void) {
    if ('\234z' != 0x9c7a || '\234zzz' >= 0) return 1;
    if ((32 >> 1) != 16) return 2;
#ifndef __STDC_VERSION__
    if (divided != 4 || __builtin_strcmp(Q(join(1,2)), "1 %:%: 2")) return 3;
#else
    if (__builtin_strcmp(Q(join(1,2)), "12")) return 4;
#endif
#if !defined(__STDC_VERSION__) || __STDC_VERSION__ < 199901L
    if (__builtin_strcmp(Q(0x1p+exp_digit), "0x1p+7")) return 5;
#else
    if (__builtin_strcmp(Q(0x1p+exp_digit), "0x1p+exp_digit")) return 6;
#endif
    /* Preserve spaces internal to an expansion, even when the
       enclosing parameter has no preprocessing tokens left. */
    if (__builtin_strcmp(Q(|ID(NOTHING())|), "| |")) return 7;
    if (__builtin_strcmp(Q(|ID( EMPTY)|), "||")) return 8;
    if (__builtin_strcmp(Q(|END(+)|), "|+ |")) return 9;
    if (__builtin_strcmp(Q(|TWICE(EMPTY EMPTY)|), "| + |")) return 10;
    if (__builtin_strcmp(Q(|AROUND(EMPTY)|), "|+ +|")) return 11;
    return 0;
}
