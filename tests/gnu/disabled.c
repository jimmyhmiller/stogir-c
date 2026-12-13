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

int main(int argc, char **argv)
{
    return run(argv) != 5 || effects != 2;
}
