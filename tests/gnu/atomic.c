// link-linux: -latomic
#include <fenv.h>
#include <float.h>
#include <stdatomic.h>

static int orders;
static int order(void) { ++orders; return __ATOMIC_SEQ_CST; }

struct packet { unsigned seq, flags, len; };
static struct packet current;
static _Atomic _Complex double ratio;

int main(void)
{
    struct packet a = { 4, 9, 3 }, b = { 7, 8, 6 }, out;
    __atomic_store(&current, &a, order());
    __atomic_exchange(&current, &b, &out, order());
    if (out.seq != 4 || out.flags != 9 || out.len != 3) return 1;
    __atomic_load(&current, &out, order());
    if (orders != 3 || out.seq != 7 || out.flags != 8 || out.len != 6) return 2;

    unsigned char c = 255;
    if (__atomic_add_fetch(&c, 2, 5) != 1 || c != 1) return 3;
    if (__atomic_fetch_nand(&c, 3, 0) != 1 || c != 254) return 4;
    if (__sync_nand_and_fetch(&c, 15) != 241 || c != 241) return 5;
    unsigned long long wide = 1ULL << 49;
    if (__sync_sub_and_fetch(&wide, 1) != (1ULL << 49) - 1) return 6;
    if (__atomic_nand_fetch(&wide, ~0ULL, 0) != ~((1ULL << 49) - 1)) return 7;
    __atomic_clear(&c, __ATOMIC_RELEASE);
    if (__atomic_test_and_set(&c, 5) || c != __GCC_ATOMIC_TEST_AND_SET_TRUEVAL) return 8;
    (atomic_thread_fence)(memory_order_acquire);
    (atomic_signal_fence)(memory_order_release);

    // A real divisor must not introduce a second division of infinity by infinity.
    ratio = DBL_MAX;
    feclearexcept(FE_ALL_EXCEPT);
    feraiseexcept(FE_DIVBYZERO);
    _Complex double v = (ratio /= DBL_MIN);
    if (!__builtin_isinf(__real__ v) || __imag__ v != 0) return 9;
    if (fetestexcept(FE_ALL_EXCEPT) != (FE_OVERFLOW | FE_INEXACT | FE_DIVBYZERO)) return 10;
    return 0;
}
