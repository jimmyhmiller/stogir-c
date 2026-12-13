// Exercise ordinary calls, explicit builtins, and a local function pointer.
long long llabs(long long);
long long llabs(long long x) { return x + 7; }
static long long indirect(long long x) { return x + 8; }

int main(void) {
    volatile long long x = -9;
    long long (*llabs_ptr)(long long) = indirect;
    if (llabs_ptr(x) != -1) return 1;
    if (__builtin_llabs(x) != 9) return 2;
    if (llabs(x) != EXPECTED) return 3;
    int *p = __builtin_alloca(sizeof(int));
    *p = 4;
    return *p - 4;
}
