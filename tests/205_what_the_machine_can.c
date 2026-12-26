// What every 64-bit Arm can is said the same on each system: programs choose how they copy by it.
#include <stdio.h>
#if defined(__aarch64__) && !(defined(__AARCH64EL__) && __ARM_FEATURE_UNALIGNED && __ARM_FEATURE_IDIV && __ARM_FEATURE_FMA && __ARM_FEATURE_CLZ)
#error "a 64-bit Arm that is said to be unable to do what each of them does"
#endif
int main(void) {
    printf("ok\n");
    return 0;
}
