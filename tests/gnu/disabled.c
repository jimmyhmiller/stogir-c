/* A disabled feature can leave declarations without definitions in the
   kernel. The empty stub and the unreachable cases cannot need them. */
extern int absent_start[], absent_end[];
extern void missing(void);

static int effects;

__attribute__((noinline))
static void disabled(const int *start, const int *end, int n) {}

static inline __attribute__((always_inline)) int normal(void *data, int n)
{
    return 1;
}

static int run(void *data)
{
    int result = 0;
    disabled(absent_start, absent_end, ++effects);
    switch (normal(data, ++effects)) {
    case 1:
        ++result;
        /* fall through */
    case 2:
        result += 4;
        break;
    case 3:
        missing();
        break;
    default:
        missing();
    }
    return result;
}

/* Passing the address of a table can be the only reference to it. */
struct ops { int (*get)(int); };
extern int absent(int);
static const struct ops unavailable = { absent };
static int inc(int x) { return x + 1; }
static const struct ops enabled = { inc };
static inline __attribute__((always_inline))
int invoke(const struct ops *ops, int value, int use)
{
    if (use) return ops->get(value);
    return value;
}

/* Only the immutable guard can exclude the increment. */
static inline __attribute__((always_inline)) _Bool active(void *p)
{
    return 0;
}
extern void not_enabled(void);
static int guarded(void *p, int n)
{
    int count = 0;
    _Bool on = active(p);
    for (int i = 0; i < n; ++i) {
        if (on) ++count;
    }
    if (count) not_enabled();
    return count;
}

static __attribute__((noinline)) void enable(_Bool *flag) { *flag = 1; }
static int live(int n)
{
    int count = 0;
    _Bool on = active(0);
    enable(&on);
    for (int i = 0; i < n; ++i) if (on) ++count;
    return count;
}
static int jump(int n)
{
    int count = 0;
    _Bool on = active(0);
    if (n) goto label;
    if (on) {
    label:
        ++count;
    }
    return count;
}

static int alternate(int value) { return value + 2; }
static const struct ops other = { alternate };
static __attribute__((noinline)) void redirect(const struct ops **p) { *p = &other; }
static inline __attribute__((always_inline)) int indirect(const struct ops *ops)
{
    redirect(&ops);
    return ops->get(10);
}

int main(int argc, char **argv)
{
    if (run(argv) != 5 || effects != 2) return 1;
    if (invoke(&unavailable, ++effects, 0) != 3 || effects != 3) return 2;
    if (invoke(&enabled, 12, 1) != 13 || indirect(&enabled) != 12) return 3;
    return guarded(argv, 7) || live(7) != 7 || jump(0) || jump(1) != 1;
}
