// A constant division by zero is no constant: it stays in code that need not
// run, sizes nothing, and is ignored where nothing evaluates it.
#include <stdio.h>
#define BUG_ON_ZERO(e) (sizeof(struct { int : -!!(e); }))
#define BUILD_BUG_ON(c) ((void)sizeof(char[1 - 2 * !!(c)]))
#define IS_CONST(x) (sizeof(int) == sizeof(*(8 ? ((void *)((long)(x) * 0l)) : (int *)8)))

static const int zero = 0, held = 5;
enum { SKIPPED = 1 ? 3 : 1 / 0, NOT_ASKED = 0 && 1 / 0, LEAST = (-2147483647 - 1) / -1 };
#ifdef __clang__
enum { FROM = held + 1 }; // GCC reads no const object here
#else
enum { FROM = 6 };
#endif
static int skipped = 1 || 1 / 0;
static int chosen = __builtin_choose_expr(1, 6, 1 / 0);
static int sized[sizeof(1LL / 0)];
static double infinite = 1.0 / 0;
struct bits { unsigned few : FROM - 1; int : 0; unsigned rest : sizeof(int) * 2; };

static int over(int a, int b) { return a / b; }
static inline int rest(int b) { return 8 % b + 1; }

__attribute__((noinline)) int run(int c)
{
    int x = 4, a[2] = { 5, 6 };
    switch (c) {
        case 0: return 1 / 0;
        case 1: return c % 0;
        case 2: x /= 0; x %= 0; return x;
        case 3: return 7 / zero;
        case 4: return a[1 / 0];
        case 5: return 1 << (1 / 0);
        case 6: return (int)(1LL / 0 + 5u / 0u + 9u % 0u);
        case 7: return (int)((__int128)1 / 0);
        case 8: return over(3, 0) + rest(0);
        case 9: { int b[2] = { 1 / 0, 2 }; return b[1]; }
        case 10: { int b[4 + 1 % 0]; b[0] = 1; return (int)sizeof b; }
        case 11: if (1 / 0) return 3; return 2;
        case 12: switch (1 / 0) { case 0: return 3; } return 4;
        case 13: return *(int *)(long)(1 / 0);
        case 14: (void)(1 / 0); return 5;
    }
    while (0 && 1 / 0) x++;
    return x + a[1];
}

int main(void)
{
    BUILD_BUG_ON(0 && 1 / 0);
    struct bits b = { ~0u, ~0u };
    printf("%d %d %d %d %d %d %d\n", SKIPPED, NOT_ASKED, LEAST, FROM, skipped, chosen, (int)sizeof sized);
    printf("%d %d %d %d\n", b.few, b.rest, infinite > 1e300, (int)BUG_ON_ZERO(0));
    printf("%d %d\n", IS_CONST(1), IS_CONST(1 / 0));
    printf("%d %d\n", (int)sizeof(1 / 0), _Generic(1 / 0, int: 4, default: 5));
    printf("%d %d\n", run(99), run(-1));
}
