#include <cpuid.h>

int main(void)
{
    unsigned a, b, c, d, vendor;
    unsigned max = __get_cpuid_max(0, &vendor);
    if (!max) return 0;
    __cpuid(0, a, b, c, d);
    if (b != vendor || a != max) return 1;
    if (__get_cpuid(0x7fffffff, &a, &b, &c, &d)) return 2;

    if (!__get_cpuid_count(1, 0, &a, &b, &c, &d)) return 3;
    int info[4];
    __cpuidex(info, 1, 0);
    // EBX contains a processor ID which may change on migration.
    return info[0] != a || info[2] != c || info[3] != d;
}
