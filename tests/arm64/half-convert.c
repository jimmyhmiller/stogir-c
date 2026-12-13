// AArch64 has direct conversions between half and both wider formats.
// Rounding the double through single first would lose its low bit here.
typedef _Float16 H;
__attribute__((noinline)) H from_single(float x) { return x; }
__attribute__((noinline)) H from_double(double x) { return x; }
__attribute__((noinline)) float to_single(H x) { return x; }
__attribute__((noinline)) double to_double(H x) { return x; }
__attribute__((noinline)) H from_int(int x) { return x; }

int main(void) {
    volatile double above = 0x1.0020000000001p0;
    volatile double below = 0x1.005ffffffffffp0;
    volatile double tiny = 0x1.0000000000001p-25;
    if (from_double(above) != 0x1.004p0f16 || from_double(below) != 0x1.004p0f16) return 1;
    if (from_single(above) != 1 || from_single(below) != 0x1.008p0f16) return 2;
    if (to_double(from_double(tiny)) != 0x1p-24 || to_single(from_single(tiny)) != 0) return 3;
    if (from_int(2049) != 2048 || from_int(2051) != 2052 || !__builtin_isinf(from_int(65520))) return 4;
    if (!__builtin_signbit(to_double(from_single(-0.0f)))) return 5;
    return 0;
}
