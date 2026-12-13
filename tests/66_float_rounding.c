/* Keep the binary32 rounding point in constant expressions. Going
   through double first can also change a literal just above a tie. */
#include <stdio.h>

static const int values[] = {
    (int)(float)16777217,
    (int)(float)16777219,
    (int)16777217.0f,
    (int)(float)(16777216.0f + 1.0f),
    (int)(float)-16777219.0,
    (int)(float)16777215.75,
    (float)0x1.00000100000001p0f > 1.0f,
    (double)(float)0x1.000001p0 == 1.0,
    (double)(float)0x1.000003p0 == 0x1.000004p0,
    (float)0x8000008000000001ULL > 0x1p63f,
};

int main(void) {
    static const int expected[] = {
        16777216, 16777220, 16777216, 16777216, -16777220, 16777216,
        1, 1, 1, 1
    };
    for (unsigned i = 0; i < sizeof(values) / sizeof(*values); i++)
        if (values[i] != expected[i]) return i + 1;
    if ((int)(double)(float)16777217 != values[0]) return 11;
    if (0x1.00000100000001p0f <= 1.0f) return 12;
    puts("binary32 rounding ok");
    return 0;
}
