int ordinary;
constexpr int missing;                              // error: requires an initializer
constexpr int read = ordinary;                       // error: not a constant value
constexpr unsigned char byte = 256;                  // error: not representable
constexpr float rounded = 16777217;                 // error: not representable
constexpr int *ptr = &ordinary;                      // error: not a constant value
constexpr int computed = (int)(1.0 + 2.0);          // error: not representable
constexpr volatile int qualified = 0;               // error: invalid type
constexpr int self = sizeof(self);                  // error: own initializer
constexpr int first = 1, last = 2;                  // error: single declarator
constexpr int tagged = sizeof(struct fresh *);      // error: tag declared
constexpr signed char text[] = u8"\xff";             // error: not representable
union both { int left, right; };
constexpr union both u = {.right = 51};
constexpr int inactive = u.left;                     // error: not a constant value
struct container { union both nested; };
constexpr struct container reset = {.nested = {.right = 5}, .nested = {}};
constexpr int old = reset.nested.right;              // error: not a constant value
int constexpr = 0;                                  // error: named object
constexpr unsigned flag = 1;
void change(void) { flag = 0; }                     // error: read-only
void local(int x)
{
    constexpr int r = x;                            // error: not a constant value
    constexpr union both v = {};
    constexpr int inactive_default = v.right;       // error: not a constant value
}
