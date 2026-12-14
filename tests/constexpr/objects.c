struct inner { unsigned a : 4, b : 4; int v; float f; };
union number { int first, second; };
struct outer { int tag; struct inner x; union number u; };

constexpr int width = 7;
constexpr struct inner source = {3, 7, 11, 1.25f};
constexpr struct outer table = {width, source, {.second = 27}};
constexpr auto copy = table;
constexpr struct inner selected = copy.x;
constexpr int *ptr = nullptr;
constexpr unsigned char bytes[] = {1, 2, 3};
constexpr unsigned char cast = (unsigned char)257;
constexpr int zero = {};
constexpr union number empty = {};
constexpr struct outer reset = {.u = {.second = 42}, .u = {}};
constexpr int from_literal = (constexpr struct inner){.v = 42}.v;
static const int *literal_address = &(constexpr int){73};
static const int *object_address = &width;
extern const int width;
extern int other(void);

static_assert(width == 7 && copy.tag == 7);
static_assert(copy.x.a == 3 && selected.b == 7 && selected.v == 11);
static_assert(copy.u.second == 27 && empty.first == 0);
static_assert(reset.u.first == 0);
static_assert(sizeof(bytes) == 3 && cast == 1 && zero == 0);
static_assert(from_literal == 42);
static_assert(_Generic(&width, const int *: 1, default: 0));
static_assert(_Generic(&ptr, int *const *: 1, default: 0));
static_assert(_Generic(&bytes[1], const unsigned char *: 1, default: 0));

static const struct outer exported = copy;
enum { position = selected.b + width };
int positions[position + 1] = { [copy.x.b + width] = selected.v };

static int local(int n)
{
    constexpr int width = 4;
    constexpr struct outer a = table;
    constexpr auto b = a;
    constexpr int c = b.x.v + width;
    static int saved = c;
    const int *address = &c;
    static_assert(width == 4 && c == 15 && b.u.second == 27);
    if (saved != 15 || *address != 15 || b.x.f != 1.25f) return 1;
    {
        int width = n;
        if (width != n) return 2;
    }
    return width != 4;
}

int main(void)
{
    if (other() != 19 || width != 7 || ptr != nullptr) return 1;
    if (positions[14] != 11 || exported.u.second != 27) return 2;
    if (bytes[2] != 3 || *literal_address != 73 || *object_address != 7) return 3;
    return local(31);
}
